#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>

namespace plugkit::ui
{
// Space is continuous. Keep the host, wheel and standalone Gallery study in sync between stops.
inline juce::String reverbSpaceText (float value, const juce::StringArray& names)
{
    if (names.isEmpty()) return {};
    const float position = std::clamp (value, 0.0f, static_cast<float> (names.size() - 1));
    const int lower = static_cast<int> (position);
    const int percent = juce::roundToInt ((position - static_cast<float> (lower)) * 100.0f);
    if (percent == 0) return names[lower];
    if (percent == 100) return names[lower + 1];
    return names[lower] + " " + juce::String (percent) + "% " + names[lower + 1];
}
} // namespace plugkit::ui
