#pragma once

// The EQ display's context menu. Copied from eq1's plugin/BandMenu.h (eq1 at d715e43), made generic over BandEditing;
// listed in eq1#231. On a selection of Bands: Bypass (Remove Bypass when every one is Bypassed), Invert Gain, Clear
// Dynamics (when the plugin has dynamics); the Shape, Slope and Stereo Placement submenus; Cut, Copy, Paste and Split;
// Delete; Select All, when given. On empty space, Paste and Select All. Each item applies to every selected Band it
// can, as one edit, and is unavailable when it applies to none: a fixed Band takes no Shape, Placement, Split or
// Delete. A submenu item is ticked only when every Band it applies to has that value. Split needs a stereo track and
// a free Band Slot, and reads "Split (N of M)" when there are free slots for only N of the M selected Stereo Bands.
// Paste needs Bands on the clipboard and a free Band Slot, and reads "Paste (N of M)" as Split does.

#include "plugkit/ui/eq/BandClipboard.h"
#include "plugkit/ui/eq/BandEditing.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace plugkit::ui::eq
{

// The Slope list, shared by the Band menu's Slope submenu and the Band panel's Slope button: 6, 12, 18, 24, 30, 36,
// 48, 72 and 96 dB/oct, then Brickwall on Cuts. Each item sets the given Bands, as one edit.
juce::PopupMenu slopeMenu (BandEditing& editing, const std::vector<int>& slots);
// A Slope as the Band panel and the Hover Card show it: "12 dB/oct", "37.5 dB/oct", or "Brickwall".
juce::String slopeText (double slope, bool brickwall);

struct BandMenu
{
    BandEditing& editing;
    std::vector<int> selection; // empty on empty space
    bool stereoPlacementAvailable;
    std::function<void()> deleteSelection;
    std::function<void()> selectAll;               // none: no Select All (the Hover Card's menu)
    std::function<void (std::vector<int>)> select; // the slots to select after Split or Paste
    juce::String clipboard;                        // the system clipboard's text
    std::function<void (const juce::String&)> copyToClipboard;
    ClipboardFormat format;

    juce::PopupMenu build() const;
};

} // namespace plugkit::ui::eq
