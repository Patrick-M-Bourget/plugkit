// Copied from eq1's plugin/DisplayRange.cpp (eq1 at 9f171ae); listed in eq1#231.

#include "DisplayRange.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

namespace plugkit::ui::display
{

int fittedDisplayRangeDb (int rangeDb, std::span<const std::optional<double>> seen, std::span<const std::optional<double>> now)
{
    jassert (seen.size() == now.size());
    const auto fits = [] (double gain, int range) { return std::abs (gain) <= range; };
    bool changedBeyond = false;
    for (size_t i = 0; i < now.size(); ++i)
    {
        const bool changed = now[i] && (i >= seen.size() || ! seen[i] || ! juce::exactlyEqual (*seen[i], *now[i]));
        changedBeyond = changedBeyond || (changed && ! fits (*now[i], rangeDb));
    }
    if (! changedBeyond)
        return rangeDb;
    for (int range : displayRanges)
        if (range < displayRanges[std::size (displayRanges) - 1]
            && std::all_of (now.begin(), now.end(), [&] (const auto& gain) { return ! gain || fits (*gain, range); }))
            return range;
    return displayRanges[std::size (displayRanges) - 1];
}

} // namespace plugkit::ui::display
