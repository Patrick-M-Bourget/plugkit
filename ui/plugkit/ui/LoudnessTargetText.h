#pragma once

#include "plugkit/LoudnessTargets.h"
#include "ParameterTable.h"
#include "staple/controls/ChoiceChip.h"

namespace plugkit::ui
{
inline juce::StringArray loudnessTargetNames()
{
    return parameterTable::choiceNames (loudness::targets, +[] (loudness::TargetInfo target) { return target.name; });
}

inline juce::String loudnessTargetText (loudness::Target id, bool menu = false)
{
    const auto& target = loudness::infoOf (id);
    if (id == loudness::Target::off)
        return target.name;
    const auto level = juce::String::fromUTF8 ("−") + juce::String (-target.lufs, 0);
    return menu ? juce::String (target.name) + " " + level : level + " (" + target.shortName + ")";
}

inline staple::ChoiceChip::Config loudnessTargetLabels()
{
    staple::ChoiceChip::Config config;
    config.text = [] (int i) { return loudnessTargetText (loudness::targets.at (static_cast<std::size_t> (i)).id); };
    config.item = [] (int i) { return loudnessTargetText (loudness::targets.at (static_cast<std::size_t> (i)).id, true); };
    return config;
}
} // namespace plugkit::ui
