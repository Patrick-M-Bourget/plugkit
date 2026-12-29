#include "VuMeter.h"
#include "staple/Fonts.h"
#include "staple/Help.h"
#include "staple/LookAndFeel.h"
#include "staple/Painting.h"
#include <cmath>

namespace plugkit::ui
{
namespace colour = staple::tokens::colour;

VuMeter::VuMeter()
    : reference ("0 VU", { "-20 dBFS", "-18 dBFS", "-14 dBFS", "-10 dBFS", "-8 dBFS" },
                 [this] { return referenceIndexValue(); },
                 [this] (int index) {
                     if (index == referenceIndexValue()) return;
                     setReferenceIndex (index);
                     if (onReferenceChanged) onReferenceChanged (index);
                 },
                 nullptr, "VU Reference")
{
    setName ("VU Meter");
    setTitle ("Output VU");
    staple::setHelp (*this, "Average output level. The needles respond more slowly than the peak meters.", "Output VU");
    staple::setHelp (reference.chip(), "Choose the sine peak level that reads 0 VU. This only changes the meter scale.", "VU Reference");
    addAndMakeVisible (reference);
    updateDescription();
}

void VuMeter::setReferenceIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (references.size())) || index == referenceIndexValue()) return;
    referenceIndex = static_cast<size_t> (index);
    reference.chip().refresh();
    updateDescription();
    repaint();
}

float VuMeter::readingDb (size_t channel) const
{
    const float level = envelope[channel];
    return level > 0 ? 20.0f * std::log10 (level) - referenceDb() : -100.0f;
}

void VuMeter::setLevels (std::array<float, 2> levels, bool single)
{
    for (auto& level : levels)
        if (! std::isfinite (level) || level < 0) level = 0;
    if (envelope == levels && mono == single) return;
    envelope = levels;
    mono = single;
    updateDescription();
    repaint (getLocalBounds().withBottom (reference.getY()));
}

void VuMeter::updateDescription()
{
    const auto text = [this] (size_t ch) {
        const float db = readingDb (ch);
        return db <= -60 ? juce::String ("below scale") : juce::String (db, 1) + " VU";
    };
    setDescription ((mono ? "Mono " + text (0) : "Left " + text (0) + ", right " + text (1))
                    + ", reference " + juce::String (referenceDb(), 0) + " dBFS");
}

void VuMeter::resized()
{
    constexpr int height = staple::tokens::footer::itemHeight;
    reference.setBounds (getLocalBounds().removeFromBottom (height).withSizeKeepingCentre (reference.getIdealWidth(), height));
}

void VuMeter::paint (juce::Graphics& g)
{
    auto face = getLocalBounds().toFloat().withTrimmedBottom (staple::tokens::footer::itemHeight);
    if (face.isEmpty()) return;
    if (! mono) paintDial (g, face.removeFromLeft (face.getWidth() / 2), 0);
    paintDial (g, face, mono ? 0 : 1);
}

void VuMeter::paintDial (juce::Graphics& g, juce::Rectangle<float> area, size_t channel) const
{
    using Look = staple::LookAndFeel;
    const auto accent = Look::accent (*this, colour::curveMain);
    const auto ink = Look::ink (*this, colour::text1);
    const auto hot = colour::dynRange;
    // VU deflection is linear in amplitude. The compressed low end is intentional.
    // Reserve space for scale marks above and both lines of text below the needle.
    const float radius = std::min ({ area.getWidth() * 0.47f, area.getHeight() * 0.70f, area.getHeight() - 68.0f });
    if (radius < 20) return;
    const auto pivot = juce::Point<float> { area.getCentreX(), area.getCentreY() + radius * 0.5f - 11.0f };
    const auto angle = [] (float db) {
        return 0.90f * (2.0f * std::min (1.0f, std::pow (10.0f, (db - 3.0f) / 20.0f)) - 1.0f);
    };
    const auto point = [&] (float db, float r) { return pivot.getPointOnCircumference (r, angle (db)); };
    const auto arc = [&] (float from, float to, float r, float width, juce::Colour tint) {
        juce::Path path;
        path.addCentredArc (pivot.x, pivot.y, r, r, 0, angle (from), angle (to), true);
        g.setColour (tint);
        g.strokePath (path, juce::PathStrokeType (width));
    };
    staple::fillSquashedRadial (g, area, area.getCentre(), radius, 0.68f,
                                Look::surface (*this, colour::refinedFaceTop).withAlpha (0.64f));
    arc (-100, 0, radius, 1.3f, accent.withAlpha (0.78f));
    arc (0, 3, radius, 2.4f, hot);
    const bool small = radius < 140;
    for (int step = -40; step <= 6; ++step)
    {
        const float db = static_cast<float> (step) * 0.5f;
        const bool major = step == -40 || step == -20 || step == -14 || step == -10 || step == -6
                        || step == -4 || step == -2 || step == 0 || step == 2 || step == 4 || step == 6;
        if (! major && ((step < -20 && step % 4 != 0) || (step < -6 && step % 2 != 0))) continue;
        g.setColour ((step > 0 ? hot : accent).withAlpha (major ? 0.9f : 0.42f));
        g.drawLine ({ point (db, radius - (major ? 11 : 6)), point (db, radius) }, major ? 1.3f : 0.8f);
        if (! major || (small && (step == -14 || step == -4 || step == -2 || step == 2 || step == 4))) continue;
        const auto pos = point (db, radius + 13);
        g.setFont (staple::labelFont());
        g.setColour (step > 0 ? hot : step == 0 ? ink : colour::text2);
        g.drawText ((step > 0 ? "+" : "") + juce::String (step / 2),
                    juce::Rectangle<float> (28, 16).withCentre (pos), juce::Justification::centred, false);
    }

    const auto level = readingDb (channel);
    const auto centre = pivot.translated (0, 18);
    g.setFont (staple::capsLabelFont());
    g.setColour (colour::text3);
    g.drawText (mono ? "MONO" : channel == 0 ? "LEFT" : "RIGHT",
                juce::Rectangle<float> (90, 14).withCentre (centre), juce::Justification::centred, false);
    g.setFont (staple::readoutValueFont());
    g.setColour (level > 3 ? hot : ink);
    const auto value = level <= -60 ? juce::String::charToString (0x2014) : (level >= 0.05f ? "+" : "") + juce::String (level, 1);
    g.drawText (value + " VU", juce::Rectangle<float> (96, 18).withCentre (centre.translated (0, 17)),
                juce::Justification::centred, false);
    const auto end = point (level, radius - 2);
    g.setColour (colour::shadow.withAlpha (0.45f));
    g.drawLine ({ pivot, end.translated (2, 2) }, 3);
    g.setColour (accent);
    g.drawLine ({ pivot, end }, 1.65f);
    g.setColour (colour::bg0);
    g.fillEllipse (pivot.x - 7, pivot.y - 7, 14, 14);
    g.setColour (accent);
    g.drawEllipse (pivot.x - 6, pivot.y - 6, 12, 12, 1.2f);
    g.fillEllipse (pivot.x - 2, pivot.y - 2, 4, 4);
}
} // namespace plugkit::ui
