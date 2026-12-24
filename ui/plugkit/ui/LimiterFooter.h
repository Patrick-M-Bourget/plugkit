#pragma once

#include "PluginFooter.h"
#include "QualityPopover.h"
#include "plugkit/TwoStageLimiter.h"
#include "staple/Help.h"

namespace plugkit::ui::limiterFooter
{

// Only a user pick loads the style's timing. Host automation and recalled
// presets can supply independent values, and reselecting a style keeps edits.
inline void chooseStyle (EditHistory& history, juce::RangedAudioParameter& style, juce::RangedAudioParameter& attack,
                         juce::RangedAudioParameter& release, int index)
{
    if (! juce::isPositiveAndBelow (index, style.getNumSteps()) || staple::choiceOf (style) == index) return;
    const auto& timing = dynamics::settingsOf (static_cast<dynamics::LimiterStyle> (index));
    const auto value = [] (juce::RangedAudioParameter& p, double plain) {
        return NewValue { &p, p.convertTo0to1 (static_cast<float> (plain)) };
    };
    history.setAsOneEdit ({ value (style, index), value (attack, timing.attackMs), value (release, timing.releaseMs) });
}

inline void configureStyle (FooterSelector& style)
{
    staple::setHelp (style.chip(), "Changing Style replaces Attack and Release together. Choosing the current style keeps your timing.", "Style");
}

inline void mountSettings (PluginFooter& footer, QualityPopover& card, FooterSelector& style)
{
    card.attachTo (card.readout(), footer);
    configureStyle (style);
    footer.addRight (style);
    footer.addRight (card.readout(), [&card] {
        return card.readout().widestIdealWidth ({ juce::String::fromUTF8 ("Sample Peak · No OS · 24 bit") });
    });
}

} // namespace plugkit::ui::limiterFooter
