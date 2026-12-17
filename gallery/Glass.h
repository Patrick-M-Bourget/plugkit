// Gallery-only material study. No processor attachments or changes to Staple.
#pragma once
#include "Gallery.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/Fonts.h"
#include <cmath>

namespace gallery::glass
{
using C = juce::Colour;
using R = juce::Rectangle<float>;
namespace palette = staple::tokens::colour;
namespace sizes = staple::tokens::knob::refined;

inline void gradient (juce::Graphics& g, R r, C top, C bottom, float radius)
{
    g.setGradientFill ({ top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false });
    g.fillRoundedRectangle (r, radius);
}

inline void text (juce::Graphics& g, juce::String str, float x, float y, float size, C ink = palette::text1)
{
    g.setColour (ink);
    g.setFont (staple::font (size, staple::Weight::semiBold));
    g.drawText (str, R (x - 95, y - 12, 190, 24), juce::Justification::centred);
}

inline void shell (juce::Graphics& g, R r, float radius)
{
    gradient (g, r, palette::refinedFaceMid, palette::raised, radius);
    g.setGradientFill ({ palette::knobRim, 0, r.getY(), palette::line1, 0, r.getBottom(), false });
    g.drawRoundedRectangle (r, radius, 1.f);
}

class Dial final : public juce::Slider
{
public:
    Dial (juce::String label, double initial, juce::String unit)
        : title (label)
    {
        setName (label);
        setSliderStyle (RotaryHorizontalVerticalDrag);
        setTextBoxStyle (NoTextBox, false, 0, 0);
        setRange (0, 1, 0.001);
        setValue (initial, juce::dontSendNotification);
        setDoubleClickReturnValue (true, initial);
        setTextValueSuffix (unit);
        setMouseDragSensitivity (190);
    }

    juce::String readout() const
    {
        const auto v = getValue();
        if (title == "GAIN") return juce::String (24 * v - 12, 1) + " dB";
        if (title == "FREQ") return juce::String (juce::roundToInt (20 * std::pow (1000., v))) + " Hz";
        return juce::String (0.3 + v * 4.7, 2);
    }

    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); hot = false; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const float x = float (getWidth()) * .5f, y = float (getHeight()) * .46f;
        const float r = (title == "GAIN" ? sizes::large : sizes::medium) / 2;
        const float angle = (float (getValue()) - .5f) * 4.8f;
        const bool lit = hot || isMouseButtonDown() || hasKeyboardFocus (false);
        auto arc = [&] (float radius, float from, float to, C c, float thickness)
        {
            juce::Path p;
            p.addCentredArc (x, y, radius, radius, 0, from, to, true);
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        R body (x-r, y-r, 2*r, 2*r);
        g.setColour (palette::meterTrack);
        g.fillEllipse (body.translated (0, 3));
        juce::ColourGradient lens (palette::refinedFaceTop, x, y-r*.7f, palette::refinedFaceEdge, x, y+r*1.2f, true);
        lens.addColour (.6, palette::refinedFaceMid);
        g.setGradientFill (lens);
        g.fillEllipse (body);
        g.setColour (lit ? palette::structureLit : palette::structure);
        g.drawEllipse (body, sizes::rim);
        // A fine bevel catches the light above the inset value arc.
        g.setGradientFill ({ palette::text1.withAlpha (lit ? .38f : .21f), x-r*.28f, y-r, palette::text1.withAlpha (0.f), x, y, false });
        g.drawEllipse (body.reduced (1), 1.f);
        gradient (g, body.reduced (8).withHeight (r*.82f), lit ? palette::fill2 : palette::surface1, palette::line1.withAlpha (0.f), r*.41f);
        const float start = title == "GAIN" ? 0.f : -2.4f;
        const float lane = r - sizes::arcInset - sizes::arcMedium/2;
        arc (lane, -2.4f, 2.4f, palette::knobRingLane, sizes::arcMedium);
        arc (lane, start, angle, palette::curveMainHalo, 5);
        arc (lane, start, angle, palette::curveMain, sizes::arcMedium);
        g.setColour (palette::structureLine);
        for (float side : { -1.f, 1.f })
        {
            const auto a = juce::degreesToRadians (side * sizes::endDotDegrees);
            g.fillEllipse (R (sizes::endDot, sizes::endDot).withCentre ({
                x + std::sin (a)*(r+sizes::endDotGap), y - std::cos (a)*(r+sizes::endDotGap) }));
        }
        text (g, readout(), x, y, r > 51 ? 21.f : 15.f);
        text (g, title, x, float (getHeight())-12.f, 12, palette::refinedLabel);
    }
private:
    juce::String title;

    bool hot = false;
};

class Scene final : public juce::Component
{
    Dial freq { "FREQ", .56, " Hz" }, gain { "GAIN", .77, " dB" }, q { "Q", .21, "" };
    juce::TextButton power { "ACTIVE" };
    float startFreq = 0, startGain = 0;
    bool dragging = false;
    juce::Point<float> node() const
    {
        return { 52 + 822 * float (freq.getValue()), 148 - 184 * (float (gain.getValue()) - .5f) };
    }
public:
    Scene()
    {
        for (auto* d : { &freq, &gain, &q })
        {
            addAndMakeVisible (*d);
            d->onValueChange = [this] { repaint(); };
        }
        freq.setBounds (212, 276, 128, 146);
        gain.setBounds (385, 254, 150, 174);
        q.setBounds (580, 276, 128, 146);
        addAndMakeVisible (power);
        power.setClickingTogglesState (true);
        power.setToggleState (true, juce::dontSendNotification);
        power.setBounds (45, 316, 112, 34);
        power.setColour (juce::TextButton::buttonOnColourId, C (0xff84f5de));
        power.setColour (juce::TextButton::textColourOnId, palette::curveMain);
        power.onClick = [this] {
            const bool active = power.getToggleState();
            power.setButtonText (active ? "ACTIVE" : "BYPASS");
            for (auto* d : { &freq, &gain, &q }) d->setAlpha (active ? 1.f : .45f);
            repaint();
        };
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = e.position.getDistanceFrom (node()) < 22;
        startFreq = float (freq.getValue());
        startGain = float (gain.getValue());
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (!dragging) return;
        freq.setValue (startFreq + e.getDistanceFromDragStartX()/822.);
        gain.setValue (startGain - e.getDistanceFromDragStartY()/184.);
    }
    void enablementChanged() override { setAlpha (isEnabled() ? 1.f : .42f); }
    void paint (juce::Graphics& g) override
    {
        gradient (g, getLocalBounds().toFloat(), palette::menu, palette::bg0, 18);
        const auto n = node();
        const auto tint = power.getToggleState() ? palette::curveMain : palette::curveMainOff;
        for (int i=0; i<10; ++i)
        {
            constexpr float hz[] { 20, 40, 100, 200, 400, 1000, 2000, 4000, 10000, 20000 };
            const float x = 52 + 274 * std::log10 (hz[i] / 20);
            g.setColour (palette::line1);
            g.drawVerticalLine (int (x), 38, 222);
            text (g, juce::StringArray { "20","40","100","200","400","1k","2k","4k","10k","20k" }[i], x, 231, 12, palette::refinedLabel);
        }
        for (int i=0; i<5; ++i) {
            g.setColour (palette::line2);
            g.drawHorizontalLine (56+i*46, 28, 892);
        }
        juce::Path curve, spectrum;
        for (int i=28; i<=892; ++i)
        {
            const float x = float (i), u = (x-n.x) * (.005f + .026f * float (q.getValue()));
            const float y = 148 + (n.y-148) * std::exp (-u*u);
            const float wave = 177 - 25*std::sin (x*.014f) - 8*std::sin (x*.068f) - 5*std::cos (x*.19f) + 4*std::sin (x*1.34f);
            if (i==28) { curve.startNewSubPath (x,y); spectrum.startNewSubPath (x,wave); }
            else { curve.lineTo (x,y); spectrum.lineTo (x,wave); }
        }
        spectrum.lineTo (892,222); spectrum.lineTo (28,222); spectrum.closeSubPath();
        g.setGradientFill ({ palette::text4, 0, 110, palette::text4.withAlpha (0.f), 0, 224, false });
        g.fillPath (spectrum);
        g.setColour (tint.withAlpha (.10f)); g.strokePath (curve, juce::PathStrokeType (9));
        g.setColour (tint); g.strokePath (curve, juce::PathStrokeType (2));
        g.fillEllipse (n.x-5,n.y-5,10,10);
        g.drawEllipse (n.x-11,n.y-11,22,22,1.5f);
        shell (g, { std::clamp (n.x-78, 20.f, 744.f), n.y-49, 156, 29 }, 14);
        text (g, freq.readout()+"    "+gain.readout(), std::clamp (n.x,98.f,822.f), n.y-35, 14);
        shell (g, { 16,248,888,185 }, 14);
        text (g, "BAND   01", 101, 289, 14);
        text (g, "Bell", 101, 382, 16);
        for (int col=0; col<2; ++col) {
            for (int j=0;j<26;++j) {
                g.setColour (j < 17 + col * 3 ? (j>17 ? palette::meter3 : palette::meter1) : palette::fill2);
                g.fillRoundedRectangle (790+float (col)*18.f, 389-float (j)*4.f, 14, 3, 1);
            }
            text (g, col ? "R" : "L", 797+float (col)*18.f, 407, 12);
        }
    }
};
}
