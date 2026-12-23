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
    style.setName ("Style");
    staple::setHelp (style.chip(), "Changing Style replaces Attack and Release together. Choosing the current style keeps your timing.", "Style");
}

inline void attachQuality (FooterReadout& quality, QualityPopover& card, juce::Component& parent)
{
    quality.setChevron (staple::TextChip::footerChevron (10.0f));
    quality.setButtonText (card.summary());
    card.attachTo (quality, parent);
}

inline void mountSettings (PluginFooter& footer, FooterReadout& quality, QualityPopover& card, FooterSelector& style)
{
    attachQuality (quality, card, footer);
    configureStyle (style);
    footer.addRight (quality);
    footer.addRight (style);
}

} // namespace plugkit::ui::limiterFooter
