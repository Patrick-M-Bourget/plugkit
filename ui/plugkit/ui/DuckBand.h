#pragma once

// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 81e7f1b): the Duck band its Trail view drew, as
// a helper any Time-effect View draws it with, in Staple's red (colour::dynRange) where delay1 named its own.

#include <juce_gui_basics/juce_gui_basics.h>

#include <span>
#include <vector>

namespace plugkit::ui
{

// The Duck band: a red band along the top and bottom edges of a time view's plot, showing a wet signal's Ducker at
// work. It is as deep as Duck says (none at 0), and deeper where the key plays: held over the gaps between notes and
// ramping in and out, as a ducker's release does, so a phrase reads as one dip rather than one per note.
//
// A view bins its Input History's key levels across its plot by age (InputHistory::bin), the newest at the left, asks
// for the band's amounts from them, and paints the band before its own sound, so the sound lies over it.
class DuckBand
{
public:
    // How the amounts come from the key: a bin counts as played where the key's envelope (InputHistory::envelope) is
    // over keyShare of its 60 dB scale; the band holds for holdBins either side of a played bin, and its edges ramp
    // over rampBins either side.
    static constexpr int holdBins = 5, rampBins = 4;
    static constexpr double keyShare = 0.25;

    // How deep the band is at each bin, 0 (the key silent) to 1 (the key playing), from the key's levels in dBFS binned
    // by age. The result is keyDb's size.
    static std::vector<double> amounts (std::span<const double> keyDb);

    // Paints the band along plot's top and bottom edges, the amounts spread evenly across its width from its left edge
    // to its right: at each, 2 px deep plus duck (0 to 1, Duck's share of its range) times 0.12 of plot's half height
    // times the amount. Filled in red at 22% and edged in red at 75%. Nothing while duck is 0 or less.
    static void paint (juce::Graphics& g, juce::Rectangle<float> plot, std::span<const double> amounts, double duck);
};

} // namespace plugkit::ui
