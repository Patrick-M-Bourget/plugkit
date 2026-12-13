#pragma once

// Copied from eq1's plugin/DisplayRangeChip.h (eq1 at 9f171ae), in namespace staple, reading and setting the Display
// Range through its owner rather than eq1's processor; listed in eq1#231.

#include "../../EditorTick.h"
#include "../../display/DisplayRange.h"
#include "TextChip.h"

#include <functional>

namespace staple
{

// The Display Range chip at a display's top right (eq1's, HANDOFF.md §4): a filled TextChip reading "±12 dB" with a
// chevron, whose menu offers ±6, 12 and 30 dB (plugkit::ui::display::displayRanges) with the current one ticked. It follows the range wherever
// it changes (a restored session, auto-zoom) on the editor's tick (EditorTick), keeping its right edge as its width
// follows its text. A screen reader reads it as "Display Range" with the range as its value.
class DisplayRangeChip : public TextChip, private plugkit::ui::EditorTick::Client
{
public:
    // rangeDb reads the Display Range, in whole dB; setRangeDb sets it from the menu.
    DisplayRangeChip (std::function<int()> rangeDb, std::function<void (int)> setRangeDb);

    // "±12 dB".
    static juce::String rangeText (int rangeDb);

    // The menu a click opens.
    juce::PopupMenu menu();

    void clicked() override;

private:
    void tick (double) override { follow(); }
    // Shows the Display Range.
    void follow();

    std::function<int()> rangeDb;
    std::function<void (int)> setRangeDb;
};

} // namespace staple
