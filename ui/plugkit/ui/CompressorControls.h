#pragma once

#include "ValueText.h"
#include "staple/controls/HeroRow.h"
#include "staple/controls/Wheel.h"

#include <functional>
#include <utility>

namespace plugkit::ui::compressor
{
// The ring contributes the remaining diameter on Release and Drive.
inline constexpr float plainDiameter = 76.0f, ringDiameter = staple::tokens::knob::gain;

// Keep the timing controls to the left of Comp. The existing drawer exposes
// independent Threshold and Ratio without replacing the style's Comp curve.
inline void addMainRow (staple::HeroRow& row, staple::HeroControl& attack, staple::HeroControl& release,
                        staple::HeroControl& comp, staple::SlideOutPanel& panel, std::function<bool()> following,
                        juce::RangedAudioParameter& threshold)
{
    auto& dial = comp.knob();
    dial.setGlyph (std::nullopt);
    dial.paintFaceContent = [&dial, follows = std::move (following), &threshold] (juce::Graphics& g, juce::Rectangle<float> face, juce::Colour ink) {
        const bool linked = follows();
        const auto reading = linked ? valueText::percent (dial.getValue()) : valueText::signedDb (threshold.convertFrom0to1 (threshold.getValue()));
        staple::paintWheelReadout (g, face.getCentre(), dial.getDiameter(), ink, reading, linked ? "" : "Manual");
    };
    row.add (attack);
    row.add (release);
    row.add (comp, &panel, "Compressor Panel", "Open Threshold, Ratio and Knee");
}
} // namespace plugkit::ui::compressor
