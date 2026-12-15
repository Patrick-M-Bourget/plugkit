#pragma once

// Cut, Copy and Paste carry Bands between instances as text on the system clipboard: XML whose root names the
// format and its version, with a Band child per Band holding its fields as PARAM children ("frequency", not
// "band3_frequency"). In Use isn't held: every Band on the clipboard is one. Copied from eq1's plugin/BandClipboard.h
// (eq1 at d715e43), made generic over the fields a Band has (BandEditing's CopiedBand); listed in eq1#231.

#include "plugkit/ui/eq/BandEditing.h"

#include <juce_data_structures/juce_data_structures.h>

#include <functional>
#include <vector>

namespace plugkit::ui::eq
{

// What a plugin's clipboard text is: its root's type and version, the other types it reads (another plugin's Bands,
// whose unknown fields Paste ignores), and how to bring an older version up to date.
struct ClipboardFormat
{
    juce::Identifier type { "plugkitBands" };
    int version = 1;
    std::vector<juce::Identifier> alsoReads;
    std::function<void (juce::ValueTree&)> migrate;
};

juce::ValueTree captureBands (const ClipboardFormat& format, const std::vector<CopiedBand>& bands);
// The clipboard text for Copy and Cut: the given Bands, in the order given.
juce::String copiedText (const ClipboardFormat& format, const BandEditing& editing, const std::vector<int>& slots);
// The Bands in tree, in order; none for a tree of another format.
std::vector<CopiedBand> readBands (const ClipboardFormat& format, const juce::ValueTree& tree);
std::vector<CopiedBand> clipboardBands (const ClipboardFormat& format, const juce::String& text);

} // namespace plugkit::ui::eq
