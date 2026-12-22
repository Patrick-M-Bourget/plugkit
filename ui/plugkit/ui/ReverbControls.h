#pragma once

#include "TimeEffectActions.h"
#include "staple/controls/ControlStrip.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/SectionTab.h"
#include "staple/controls/Wheel.h"

#include <algorithm>
#include <array>

namespace plugkit::ui::reverbControls
{
// Reverb1's Tone is a standard dial and a unipolar ring. Brightness shapes
// the tank independently of Low Cut, so the arc always starts at Off.
inline void configureTone (staple::LabelledKnob& tone, staple::ParameterRing& lowCut)
{
    tone.setLook (staple::Knob::Look::refined, staple::Icon::tone);
    tone.knob().setTitle ("Brightness");
    tone.setHint ("Turn the centre for a darker or brighter tail. The outer ring cuts bass.");
    staple::setHelp (tone.knob(), tone.hintText(), "Brightness");
    staple::useUnitEntry (tone.knob(), "Hz");
    lowCut.setStyle (staple::ParameterRing::Style::hairline);
    lowCut.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    lowCut.textFromValueFunction = [off = lowCut.getMinimum()] (double hz) {
        return hz <= off ? juce::String ("Off") : valueText::frequency (hz);
    };
    lowCut.spokenValue = lowCut.textFromValueFunction;
    staple::setHelp (lowCut, "Drag right to remove more bass from the reverb. Fully left turns Low Cut off.", "Low Cut");
}

// Measure Tone after attaching Low Cut. Reserve the same margin for each pair
// of faces so adding a ring never lifts a knob above its opposite number.
inline juce::Rectangle<int> stripBounds (juce::Rectangle<int> area, const staple::LabelledKnob& tone, float wheel)
{
    return staple::ControlStrip::bounds (area, staple::SectionTab::idealHeight() + 4 + tone.idealHeight() + 12, wheel);
}

inline juce::Rectangle<int> layOut (staple::ControlStrip& strip, staple::Wheel& wheel,
                                    staple::LabelledKnob& shimmer, staple::LabelledKnob& distance,
                                    staple::LabelledKnob& tone, staple::LabelledKnob& character,
                                    staple::LabelledKnob& width, staple::LabelledKnob& mix,
                                    staple::ParameterRing& pitch, staple::ParameterRing& lowCut,
                                    staple::ParameterRing& duck, staple::SectionTab& tab)
{
    namespace spacing = staple::tokens::strip;
    namespace layout = staple::tokens::layout;
    using Dial = staple::LabelledKnob;
    const auto bounds = strip.getBounds();
    const int centre = bounds.getCentreX(), names = bounds.getBottom() - 12 - Dial::labelHeight;
    const float diameter = wheel.knob().getDiameter();
    strip.setBulge (static_cast<float> (centre - bounds.getX()), diameter);
    wheel.setBounds (centre - wheel.idealWidth() / 2, names - wheel.labelTop(), wheel.idealWidth(), wheel.idealHeight());

    constexpr int inner = spacing::mediumToWheel, next = inner + spacing::toMedium;
    constexpr int third = next + spacing::smallPitch, outer = third + spacing::smallPitch;
    const double fit = std::min (1.0, (bounds.getWidth() * 0.5 - layout::gap)
                                      / (outer + static_cast<double> (staple::tokens::knob::refined::small)));
    const auto at = [=] (int offset) { return centre + juce::roundToInt (offset * fit); };
    const int column = juce::roundToInt (spacing::smallPitch * fit);
    const int small = names - Dial::gap - shimmer.knob().getIdealSize() / 2;
    const int medium = names - Dial::gap - tone.knob().getIdealSize() / 2;
    const auto place = [&] (Dial& dial, int offset, int y) {
        const int w = std::max (column, dial.knob().getIdealSize());
        dial.alignInColumn ({ at (offset) - w / 2, 0, w, 0 }, y, names);
    };
    place (shimmer, -(inner + outer) / 2, small);
    place (distance, -inner, medium);
    place (tone, inner, medium);
    place (character, next, small);
    place (width, third, small);
    place (mix, outer, small);
    for (auto [ring, dial] : { std::pair { &pitch, &shimmer }, std::pair { &lowCut, &tone }, std::pair { &duck, &mix } })
        ring->setBounds (dial->knob().getBounds() + dial->getPosition());

    const int w = tab.idealWidth();
    tab.setBounds (std::min (at (outer) - w / 2, bounds.getRight() - layout::gap - w),
                   staple::ControlStrip::displayBottom (bounds, diameter) + 4, w, tab.idealHeight());
    // Pre-delay is retargeted for Sync by each host. Return its column down to the name line.
    return { at (-outer) - column / 2, small, column, names - small };
}

} // namespace plugkit::ui::reverbControls
