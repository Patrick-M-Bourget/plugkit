#pragma once

#include "ThresholdLine.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/HeroControl.h"
#include "staple/controls/HeroRow.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/RangeRing.h"

namespace plugkit::ui::gate
{
inline juce::String characterText (double c)
{
    return c < 0.2 ? "Tight" : c < 0.4 ? "Fairly tight" : c < 0.6 ? "Balanced" : c < 0.8 ? "Fairly natural" : "Natural";
}

inline std::array<juce::NormalisableRange<double>, 3> timingTravel (double attackMin, double attackMax, double holdMax,
                                                                   double releaseMin, double releaseMax)
{
    juce::NormalisableRange<double> hold { 0, holdMax };
    hold.setSkewForCentre (50.0);
    const auto logTime = [] (double low, double high) {
        return juce::NormalisableRange<double> { low, high,
            [] (double start, double end, double share) { return start * std::pow (end / start, share); },
            [] (double start, double end, double value) { return std::log (value / start) / std::log (end / start); } };
    };
    return { logTime (attackMin, attackMax), hold, logTime (releaseMin, releaseMax) };
}

// Same face meanings in the editor and its studies. Ratio and its Knee
// ring follow Comp1. Cut shapes belong on the dials beside the power toggles.
inline void configureAdvanced (staple::LabelledKnob& attack, staple::LabelledKnob& hold, staple::LabelledKnob& release,
                               staple::LabelledKnob& lowCut, staple::LabelledKnob& highCut, staple::LabelledKnob& ratio,
                               staple::ParameterRing& knee, staple::LabelledKnob& lookahead)
{
    constexpr auto refined = staple::Knob::Look::refined;
    using Icon = staple::Icon;
    attack.setLook (refined, Icon::attack);
    hold.setLook (refined, Icon::lookahead);
    release.setLook (refined, Icon::release);
    lowCut.setLook (refined, Icon::lowCut);
    highCut.setLook (refined, Icon::highCut);
    ratio.setLook (refined, Icon::transients);
    knee.setStyle (staple::ParameterRing::Style::hairline);
    lookahead.setLook (refined, Icon::lookahead);
}

// Both owners supply the same existing controls and attach their own parameters.
inline void configureRow (staple::HeroRow& row, staple::HeroControl& character, staple::HeroControl& threshold,
                          staple::HeroControl& depth, staple::RangeRing& ring, juce::RangedAudioParameter& hysteresis)
{
    for (auto* hero : { &character, &threshold, &depth })
    {
        hero->knob().setLook (staple::Knob::Look::refined);
        row.add (*hero);
    }
    character.knob().textFromValueFunction = characterText;
    character.knob().spokenValue = characterText;
    depth.knob().spokenValue = [] (double value) { return valueText::signedDb (-value); };
    character.knob().setGlyph (staple::Icon::character);
    character.setEnds ("Tight", "Natural");
    character.setHint ("Move Attack, Hold and Release together for the selected source.");
    depth.knob().setGlyph (staple::Icon::distance);
    depth.setHint ("Set the maximum attenuation in Gate or Duck mode.");
    threshold.knob().setDecibelFace();
    threshold.setHint ("Set the opening level. Drag the outer ring to adjust hysteresis.");
    ring.describe (hysteresis);
    ring.textFromValueFunction = [] (double db) { return valueText::signedDb (db, { .plus = false }); };
    ring.spokenValue = ring.textFromValueFunction;
    ring.setDoubleClickReturnValue (true, hysteresis.convertFrom0to1 (hysteresis.getDefaultValue()));
    ring.setPlacement (staple::RangeRing::Placement::belowValue);
    ring.setLane (staple::ParameterRing::lane, staple::ParameterRing::offset);
    ring.setActive (true);
    threshold.addRing (ring);
    staple::setHelp (ring, "Set how far below Threshold the signal must fall to close the gate.", "Hysteresis");
}

inline void linkGuides (staple::Knob& threshold, staple::Knob& depth, ThresholdLine& open, CloseLine& close, DepthLine& floor)
{
    using SafeKnob = juce::Component::SafePointer<staple::Knob>;
    open.onGuideHover = [knob = SafeKnob (&threshold)] (bool on) { if (knob) knob->highlightFromGraph (on, false); };
    close.onGuideHover = [knob = SafeKnob (&threshold)] (bool on) { if (knob) knob->highlightFromGraph (on, true); };
    floor.onGuideHover = [knob = SafeKnob (&depth)] (bool on) { if (knob) knob->highlightFromGraph (on, false); };
    const auto light = [] (auto guide, bool on) {
        if (guide && guide->controlHighlighted != on)
        {
            guide->controlHighlighted = on;
            guide->repaint();
        }
    };
    threshold.onLitChange = [&threshold, light, line = juce::Component::SafePointer<ThresholdLine> (&open),
                             offset = juce::Component::SafePointer<CloseLine> (&close)] {
        light (line, threshold.isLit());
        light (offset, threshold.isRingLit());
    };
    depth.onLitChange = [&depth, light, line = juce::Component::SafePointer<DepthLine> (&floor)] { light (line, depth.isLit()); };
}
} // namespace plugkit::ui::gate
