// Copied from eq1's plugin/DisplayRangeChip.cpp (eq1 at 9f171ae), in namespace staple, reading and setting the Display
// Range through its owner; listed in eq1#231.

#include "DisplayRangeChip.h"

#include "../../ValueText.h"

#include <algorithm>

namespace staple
{

namespace
{
using plugkit::ui::display::displayRanges;

juce::StringArray rangeNames()
{
    juce::StringArray names;
    for (int db : displayRanges)
        names.add (DisplayRangeChip::rangeText (db));
    return names;
}

ChoiceChip::Config rangeChoices (std::function<int()> get, std::function<void (int)> set)
{
    ChoiceChip::Config options;
    options.shown = [get] {
        return static_cast<int> (std::find (std::begin (displayRanges), std::end (displayRanges), get()) - std::begin (displayRanges));
    };
    options.choose = [set] (int index) { set (displayRanges[index]); };
    options.look = TextChip::Look::filled;
    options.menuWidth = 93;
    options.rowHeight = 26;
    options.anchorRight = true;
    return options;
}
} // namespace

juce::String DisplayRangeChip::rangeText (int rangeDb)
{
    // Plus or minus the range, in whole dB (ValueText's dB with no sign of its own).
    return juce::String::charToString (0x00B1) + plugkit::ui::valueText::signedDb (rangeDb, { .decimals = 0, .plus = false });
}

DisplayRangeChip::DisplayRangeChip (std::function<int()> get, std::function<void (int)> set)
    : ChoiceChip ("Display Range", rangeNames(), rangeChoices (std::move (get), std::move (set)))
{
    setChevron (footerChevron (8.0f));
}

} // namespace staple
