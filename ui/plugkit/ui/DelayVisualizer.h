#pragma once

#include "TimeEffectView.h"
#include "FieldFloor.h"
#include "ValueText.h"
#include "plugkit/NoteValue.h"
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
    static constexpr int noteCount = 24;
    static juce::StringArray notes() { return valueText::noteValueNames (noteCount); }
    enum class View { trail, field };

    DelayVisualizer (juce::RangedAudioParameter& note, juce::RangedAudioParameter& feedback, juce::RangedAudioParameter& width)
        : TimeEffectView ("Ping-pong", { "Trail", "Field" }),
          first (addHandle (note, "First echo", Axis::horizontal, [this] (double from, float px, bool fine) {
              const float delta = px * (fine ? 0.25f : 1.0f);
              // Keep the original drag scale even if a longer note expands the visible span.
              const double span = spanFor (duration (from));
              const float target = positionAt (duration (from), span) + delta;
              int best = 0;
              for (int i = 1; i < divisions; ++i)
                  if (std::abs (positionAt (duration (i), span) - target) < std::abs (positionAt (duration (best), span) - target))
                      best = i;
              return static_cast<double> (best);
          })),
          tail (addHandle (feedback, "Feedback", Axis::vertical, [] (double from, float px, bool fine) {
              return from + px * (fine ? 0.125 : 0.5);
          })),
          left (widthHandle (width, false)), right (widthHandle (width, true))
    {
        divisions = note.getNumSteps();
        jassert (divisions == noteCount || divisions == 6);
        if (divisions != noteCount) divisions = 6;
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
    int divisions = noteCount;
    double duration (double value) const
    {
        const int i = juce::jlimit (0, divisions - 1, juce::roundToInt (value));
        // Preserve the original six-choice study for clients that still supply it.
        constexpr std::array<int, 6> legacy { 6, 9, 10, 12, 13, 15 };
        return quarterNotes (noteValueAt (divisions == 6 ? legacy[static_cast<size_t> (i)] : i, noteCount));
    }
    double tempo = 120;
    InputHistory history { 8, 512 };
    FieldFloor floor;
    bool field() const { return view() == 1; }
    Handle& widthHandle (juce::RangedAudioParameter& p, bool positive)
    {
        return addHandle (p, "Width", Axis::horizontal, [positive] (double from, float px, bool fine) {
            return FieldFloor::widthDraggedBy (from, px, fine, positive, { 0, 100 }, 180);
        });
    }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30, 40).withTrimmedTop (12); }
    static double spanFor (double step)
    {
        double span = 4;
        while (span < step * 2) span *= 2;
        return span;
    }
    double interval() const { return duration (first.getValue()); }
    double visibleBeats() const { return spanFor (interval()); }
    float positionAt (double beat, double span) const
    {
        return field() ? -floor.point (4 * beat / span, 0).y : plot().getX() + plot().getWidth() * static_cast<float> (beat / span);
    }
    float position (double beat) const { return positionAt (beat, visibleBeats()); }
    int count() const { return static_cast<int> (visibleBeats() / interval()); }
    juce::Point<float> echo (int n) const
    {
        const double beat = interval() * n;
        const double pan = (n % 2 ? -1 : 1) * left.getValue() / 100;
        if (field()) return floor.point (4 * beat / visibleBeats(), pan);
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
            const auto mark = [this] (int depth) {
                const int beats = juce::roundToInt (depth * visibleBeats() / 4);
                return juce::String (beats) + (beats == 1 ? " beat" : " beats");
            };
            floor.paintDepthMarks (g, { { 1, mark (1) }, { 2, mark (2) }, { 4, mark (4) } });
            floor.paintWidth (g, left.parameter().getCurrentValueAsText(), left.isLit(), right.isLit(), accent());
        }
        else
        {
            g.setFont (staple::font (11, staple::Weight::medium));
            for (int i = 0; i <= 16; ++i)
            {
                float x = position (i * visibleBeats() / 16);
                g.setColour (c::refinedLabel.withAlpha (i % 4 ? 0.08f : 0.26f));
                g.drawLine (x, area.getY(), x, area.getBottom());
                if (i % 4 == 0)
                {
                    g.setColour (c::refinedLabel);
                    g.drawText (i == 0 ? "IN" : juce::String (juce::roundToInt (i * visibleBeats() / 16)), juce::Rectangle<float> (40, 16).withCentre ({ x, area.getBottom() + 14 }), juce::Justification::centred);
                }
            }
            g.setColour (c::refinedLabel.withAlpha (0.26f));
            g.drawLine (area.getX(), mid, area.getRight(), mid);
            for (auto r : history.readings())
            {
                if (r.age * tempo > visibleBeats() * 60) continue;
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
