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

using timeEffect::stripBounds;

inline juce::Rectangle<int> layOut (staple::ControlStrip& strip, staple::Wheel& wheel,
                                    staple::LabelledKnob& shimmer, staple::LabelledKnob& distance,
                                    staple::LabelledKnob& tone, staple::LabelledKnob& character,
                                    staple::LabelledKnob& width,
                                    staple::ParameterRing& pitch, staple::ParameterRing& lowCut,
                                    staple::ParameterRing& duck, staple::SectionTab& tab)
{
    const auto pre = timeEffect::layOutStrip (strip, wheel, shimmer, distance, tone, character, width, lowCut, duck, tab);
    pitch.setBounds (shimmer.knob().getBounds() + shimmer.getPosition());
    return pre;
}

} // namespace plugkit::ui::reverbControls
