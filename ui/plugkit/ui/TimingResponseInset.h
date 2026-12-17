#pragma once

#include "KeyboardSlider.h"
#include "staple/Tokens.h"
#include "staple/LookAndFeel.h"
#include "staple/Fonts.h"
#include "staple/controls/HandlePainting.h"
#include <cmath>
#include <vector>

namespace plugkit::ui
{
// Comp1 supplies the response on the message thread. Each half starts at its own
// time origin (burst start, burst end). Positive reduction hangs from the top.
class TimingResponseInset final : public juce::Component
{
public:
    struct Sample { double ms, reductionDb; };

    class Handle final : public KeyboardSlider
    {
    public:
        Handle (const juce::String& label, double low, double high)
            : KeyboardSlider (label)
        {
            setTitle (label);
            setRange (low, high);
            setSliderStyle (LinearHorizontal);
            setTextBoxStyle (NoTextBox, false, 0, 0);
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            setTextValueSuffix (" ms");
            setArrowSteps (low, low * 0.1);
            setScrollWheelEnabled (false);
        }
        void finish() { endMouseDrag(); keyStateChanged (false); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! isEnabled() || ! e.mods.isLeftButtonDown()) return;
            startMouseDrag (e.getEventRelativeTo (getParentComponent()), DragAxis::horizontal);
            repaint();
        }
        void mouseDrag (const juce::MouseEvent& e) override { continueMouseDrag (e.getEventRelativeTo (getParentComponent())); }
        void mouseUp (const juce::MouseEvent&) override { endMouseDrag(); repaint(); }
        void paint (juce::Graphics& g) override
        {
            staple::handles::paint (g, getLocalBounds().toFloat().getCentre(),
                { 5.5f, isMouseDragging() || hasKeyboardFocus (false), isMouseOver(), 1.0f,
                  staple::LookAndFeel::accent (*this, staple::tokens::colour::curveMain) });
        }
        double valueDraggedBy (double from, float pixels, bool fine) override
        {
            return (from + offsetMs) * std::pow (axisRatio, pixels * (fine ? 0.1 : 1.0) / axisWidth) - offsetMs;
        }
        double axisWidth = 1, axisRatio = 1, offsetMs = 0;
    };

    // Bind these sliders via SliderParameterAttachment or onDragStart/onValueChange/onDragEnd.
    Handle attack { "Attack", 0.1, 100 }, release { "Release", 5, 2000 };
    TimingResponseInset()
    {
        for (auto* knob : { &attack, &release })
            addAndMakeVisible (*knob);
        setInterceptsMouseClicks (false, true);
    }
    ~TimingResponseInset() override { attack.finish(); release.finish(); }

    // Supply ascending positive times and nonnegative reduction in dB.
    void setResponse (std::vector<Sample> rise, std::vector<Sample> recovery, double holdMs = 0)
    {
        release.offsetMs = std::max (0.0, holdMs);
        curves[0] = std::move (rise);
        curves[1] = std::move (recovery);
        for (auto& curve : curves)
        {
            double last = 0;
            for (auto point : curve)
            {
                if (point.ms <= last || ! std::isfinite (point.ms) || ! std::isfinite (point.reductionDb) || point.reductionDb < 0)
                {
                    curve.clear();
                    break;
                }
                last = point.ms;
            }
        }
        peak = 0.001;
        for (auto& curve : curves)
            for (auto point : curve)
                peak = std::max (peak, point.reductionDb);
        resized();
        repaint();
    }
    void resized() override
    {
        layout (0, attack);
        layout (1, release);
    }
    void paint (juce::Graphics& g) override
    {
        namespace c = staple::tokens::colour;
        auto accent = staple::LookAndFeel::accent (*this, c::curveMain);
        g.setColour (staple::LookAndFeel::surface (*this, c::refinedFaceEdge));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10);
        for (int i : { 0, 1 })
        {
            auto area = plot (i);
            auto& h = i == 0 ? attack : release;
            g.setFont (staple::font (11, staple::Weight::medium));
            g.setColour (c::refinedLabel);
            g.drawText (h.getTitle().toUpperCase(), area.withY (9).withHeight (16), juce::Justification::centredLeft);
            g.setColour (accent);
            g.drawText (juce::String (h.getValue(), h.getValue() < 10 ? 2 : 1) + " ms",
                        area.withY (9).withHeight (16), juce::Justification::centredRight);
            if (curves[i].size() < 2) continue;
            g.setFont (staple::font (10, staple::Weight::medium));
            for (double ms = curves[i].front().ms; std::isfinite (ms) && ms <= curves[i].back().ms * 1.001; ms *= 10)
            {
                float x = xAt (i, ms);
                g.setColour (c::line1);
                g.drawLine (x, area.getY(), x, area.getBottom());
                g.setColour (c::refinedLabel);
                g.drawText (ms >= 1000 ? juce::String (ms / 1000) + "s" : juce::String (ms) + "ms",
                            juce::Rectangle<float> (50, 16).withCentre ({ x, area.getBottom() + 16 }), juce::Justification::centred);
            }
            g.setColour (accent.withAlpha (0.16f));
            g.fillPath (fills[i]);
            g.setColour (accent);
            g.strokePath (lines[i], juce::PathStrokeType (1.7f));
        }
    }
private:
    std::vector<Sample> curves[2];
    juce::Path lines[2], fills[2];
    double peak = 1;
    juce::Rectangle<float> plot (int i) const
    {
        const float half = static_cast<float> (getWidth()) * 0.5f;
        return { half * static_cast<float> (i) + 23, 37, std::max (1.0f, half - 46), std::max (1.0f, static_cast<float> (getHeight()) - 72) };
    }
    float xAt (int i, double ms) const
    {
        const auto& curve = curves[i];
        return plot (i).getX() + plot (i).getWidth() * static_cast<float> (std::log (ms / curve.front().ms) / std::log (curve.back().ms / curve.front().ms));
    }
    void layout (int i, Handle& h)
    {
        const auto& curve = curves[i];
        h.setVisible (curve.size() >= 2);
        if (! h.isVisible()) return;
        const auto area = plot (i);
        h.axisWidth = area.getWidth();
        h.axisRatio = curve.back().ms / curve.front().ms;
        const float x = xAt (i, std::clamp (h.getValue() + h.offsetMs, curve.front().ms, curve.back().ms));
        auto previous = area.getTopLeft();
        float y = previous.y;
        lines[i].clear();
        for (auto& point : curve)
        {
            juce::Point<float> at { xAt (i, point.ms), area.getY() + area.getHeight() * static_cast<float> (point.reductionDb / peak) };
            if (&point == &curve.front())
                lines[i].startNewSubPath (at);
            else
            {
                lines[i].lineTo (at);
                if (previous.x <= x && x <= at.x && at.x > previous.x)
                    y = juce::jmap (x, previous.x, at.x, previous.y, at.y);
            }
            previous = at;
        }
        fills[i] = lines[i];
        fills[i].lineTo (area.getTopRight());
        fills[i].lineTo (area.getTopLeft());
        fills[i].closeSubPath();
        h.setBounds (juce::Rectangle<int> (24, 24).withCentre ({ juce::roundToInt (x), juce::roundToInt (y) }));
    }
};
}
