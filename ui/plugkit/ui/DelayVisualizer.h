#pragma once

#include "TimeEffectView.h"
#include "FieldFloor.h"
#include "InputHistory.h"
#include "staple/Fonts.h"
#include <array>
#include <cmath>

namespace plugkit::ui
{
// A beat-synced ping-pong delay. Supply a choice in the order below and
// feedback and width in percent. History is supplied on the message thread.
class DelayVisualizer final : public TimeEffectView
{
public:
    static juce::StringArray notes() { return { "1/16", "1/8", "1/8 dotted", "1/4", "1/4 dotted", "1/2" }; }
    enum class View { trail, field };

    DelayVisualizer (juce::RangedAudioParameter& note, juce::RangedAudioParameter& feedback, juce::RangedAudioParameter& width)
        : TimeEffectView ("Ping-pong", { "Trail", "Field" }),
          first (addHandle (note, "First echo", Axis::horizontal, [this] (double from, float px, bool fine) {
              const float delta = px * (fine ? 0.25f : 1.0f);
              const float target = position (beats[index (from)]) + delta;
              size_t best = 0;
              for (size_t i = 1; i < beats.size(); ++i)
                  if (std::abs (position (beats[i]) - target) < std::abs (position (beats[best]) - target))
                      best = i;
              return static_cast<double> (best);
          })),
          tail (addHandle (feedback, "Feedback", Axis::vertical, [] (double from, float px, bool fine) {
              return from + px * (fine ? 0.125 : 0.5);
          })),
          left (widthHandle (width, false)), right (widthHandle (width, true))
    {
        viewSwitch().setRefined (true);
        setStateWords ("Echoing", "Frozen");
        setFrozenCaption ("Holding echoes");
        onViewPicked = [this] (int i) { show (i == 0 ? View::trail : View::field); };
        for (auto* handle : { &first, &tail, &left, &right })
            handle->onValueChange = [this] { update(); };
        first.setArrowSteps (1, 1);
        show (View::trail);
    }
    void show (View next)
    {
        setView (static_cast<int> (next));
        first.setAxis (field() ? Axis::vertical : Axis::horizontal);
        left.setVisible (field());
        right.setVisible (field());
        update();
    }
    void pushInput (double db, double seconds)
    {
        if (isFrozen()) return;
        history.add (db, db, seconds);
        repaint();
    }
    void setTempo (double bpm) { tempo = juce::jlimit (30.0, 300.0, bpm); repaint(); }
    void resized() override
    {
        TimeEffectView::resized();
        floor.setArea (getLocalBounds().toFloat().withTrimmedTop (22));
        update();
    }
    Handle& first;
    Handle& tail;
    Handle& left;
    Handle& right;

private:
    using Axis = Handle::Axis;
    static constexpr std::array<double, 6> beats { 0.25, 0.5, 0.75, 1, 1.5, 2 };
    double tempo = 120;
    InputHistory history { 8, 512 };
    FieldFloor floor;
    static size_t index (double value) { return static_cast<size_t> (juce::jlimit (0, 5, juce::roundToInt (value))); }
    bool field() const { return view() == 1; }
    Handle& widthHandle (juce::RangedAudioParameter& p, bool positive)
    {
        return addHandle (p, "Width", Axis::horizontal, [positive] (double from, float px, bool fine) {
            return FieldFloor::widthDraggedBy (from, px, fine, positive, { 0, 100 }, 180);
        });
    }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30, 40).withTrimmedTop (12); }
    float position (double beat) const
    {
        return field() ? -floor.point (beat, 0).y : plot().getX() + plot().getWidth() * static_cast<float> (beat / 4);
    }
    double interval() const { return beats[index (first.getValue())]; }
    int count() const { return static_cast<int> (4 / interval()); }
    juce::Point<float> echo (int n) const
    {
        const double beat = interval() * n;
        const double pan = (n % 2 ? -1 : 1) * left.getValue() / 100;
        if (field()) return floor.point (beat, pan);
        const double level = std::pow (tail.getValue() / 100, n - 1);
        return { position (beat), plot().getCentreY() + plot().getHeight() * static_cast<float> (0.44 * (n % 2 ? -1 : 1) * (0.5 + 0.5 * std::abs (pan)) * level) };
    }
    void update()
    {
        first.place (echo (1));
        tail.place (echo (count()));
        for (bool positive : { false, true })
            (positive ? right : left).place (floor.widthArrow (positive), floor.widthGrab (positive));
        repaint();
    }
    void paintView (juce::Graphics& g) override
    {
        namespace c = staple::tokens::colour;
        const auto area = plot();
        const float mid = area.getCentreY();
        if (field())
        {
            floor.paintGrid (g);
            floor.paintInput (g, history.shownInputDb(), hintAlpha());
            floor.paintDepthMarks (g, { { 1, "1 beat" }, { 2, "2 beats" }, { 4, "4 beats" } });
            floor.paintWidth (g, left.parameter().getCurrentValueAsText(), left.isLit(), right.isLit(), accent());
        }
        else
        {
            g.setFont (staple::font (11, staple::Weight::medium));
            for (int i = 0; i <= 16; ++i)
            {
                float x = position (i * 0.25);
                g.setColour (c::refinedLabel.withAlpha (i % 4 ? 0.08f : 0.26f));
                g.drawLine (x, area.getY(), x, area.getBottom());
                if (i % 4 == 0)
                {
                    g.setColour (c::refinedLabel);
                    g.drawText (i == 0 ? "IN" : juce::String (i / 4), juce::Rectangle<float> (40, 16).withCentre ({ x, area.getBottom() + 14 }), juce::Justification::centred);
                }
            }
            g.setColour (c::refinedLabel.withAlpha (0.26f));
            g.drawLine (area.getX(), mid, area.getRight(), mid);
            for (auto r : history.readings())
            {
                if (r.age * tempo > 240) continue;
                float x = position (r.age * tempo / 60);
                float h = area.getHeight() * 0.14f * juce::Decibels::decibelsToGain (static_cast<float> (r.inputDb));
                g.drawLine (x, mid - h, x, mid + h, 2);
            }
        }
        for (int i = count(); i >= 1; --i)
        {
            const auto p = echo (i);
            float level = static_cast<float> (std::pow (tail.getValue() / 100, i - 1));
            g.setColour (accent().withAlpha (0.15f + level * 0.8f));
            if (field())
            {
                if (i > 1) g.drawLine ({ echo (i - 1), p }, 1.3f);
                const float side = 5 + 23 * level;
                g.fillEllipse (juce::Rectangle<float> (side, side).withCentre (p));
            }
            else
            {
                const float secondary = area.getHeight() * 0.22f * level * static_cast<float> (1 - left.getValue() / 100);
                g.drawLine (p.x, mid + (i % 2 ? secondary : -secondary), p.x, p.y, 5);
                g.fillEllipse (p.x - 3, p.y - 3, 6, 6);
            }
        }
        for (auto* h : { &first, &tail })
        {
            paintHandle (g, *h);
            if (h->isLit()) paintPill (g, h->centre(), h->parameter().getCurrentValueAsText(), true, h->centre().x < area.getCentreX());
        }
    }
};
}
