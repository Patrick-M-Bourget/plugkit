#pragma once

// What an EQ display shows in a frame, for its layers (CurvesLayer, HandlesLayer, GhostLayer) to draw: a set of Bands
// of any size, each plugkit's BandSettings with eq1's dynamics where a plugin has them. Copied from eq1's
// plugin/display/DisplayFrame.h (eq1 at d715e43), made generic over the Band set; listed in eq1#231.

#include "plugkit/Band.h"
#include "plugkit/BandResponse.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/ui/display/DisplayGeometry.h"
#include "plugkit/ui/staple/Tokens.h"

#include <juce_graphics/juce_graphics.h>

#include <iterator>
#include <optional>
#include <set>
#include <span>

namespace plugkit::ui::eq
{
using display::DisplayGeometry;

// One Band as the display draws it: its EQ as heard (Gain under any Gain Scale), and its dynamics, which a plugin
// without them leaves at 0 and off.
struct DisplayBand
{
    BandSettings eq;
    double dynamicRange = 0.0; // dB, as heard
    bool dynamicsBypass = false;
    bool mappedHeight = false; // A fixed filter with a vertical parameter such as resonance.

    JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")
    bool operator== (const DisplayBand&) const = default;
    JUCE_END_IGNORE_WARNINGS_GCC_LIKE
};

// True when the Band's Live Gain moves with its detection signal.
inline bool isDynamic (const DisplayBand& band) { return hasDynamics (band.eq.shape) && band.dynamicRange != 0.0; }

// What the display shows this frame. Band Slots count from 1: bands[slot - 1].
class BandParameters;
struct EqFrame
{
    std::span<const DisplayBand> bands;
    // The Gain each Band is drawn with: its Live Gain while it is a Dynamic Band, else its Gain.
    std::span<const double> drawnGains;
    const std::set<int>& selected;
    int soloedSlot = 0;
    bool dragging = false; // the selected Bands are being dragged
    bool dragCard = false; // the editable card already follows this node
    std::optional<juce::Rectangle<float>> marquee;
    bool allInUseMessage = false; // "All 24 Bands are in use", with the set's size
    double sampleRate = assumedSampleRate;
    bool mono = false;
    std::span<const float> hover; // each Band's hover fade, 0 to 1
    float globalBypass = 0.0f;    // Global Bypass's fade, 0 to 1
    // Fixed filters may use a different transfer function. The curve and hit test must agree.
    using Response = double (*) (const BandSettings&, double hz, double sampleRate);
    Response responseDb = nullptr;
    int passes = 1;
    const BandParameters* parameters = nullptr;

    int slots() const { return static_cast<int> (bands.size()); }
    const DisplayBand& band (int slot) const { return bands[static_cast<size_t> (slot - 1)]; }
    // Bypassed, or a Side Band on mono, which has nothing to process.
    bool silent (int slot) const
    {
        const auto& eq = band (slot).eq;
        return eq.bypass || (mono && eq.placement == StereoPlacement::Side);
    }
};

// Each Band Slot keeps its own colour from the suite's palette, and its bypassed one.
inline juce::Colour bandColour (int slot) { return staple::tokens::band[static_cast<size_t> (slot - 1) % std::size (staple::tokens::band)]; }
inline juce::Colour bandBypassedColour (int slot)
{
    return staple::tokens::bandBypassed[static_cast<size_t> (slot - 1) % std::size (staple::tokens::bandBypassed)];
}

// Where a Band's handle sits: a Shape without Gain on the 0 dB line, one beyond the Display Range at its edge.
inline juce::Point<float> handleOf (const DisplayGeometry& geometry, const BandSettings& band, bool mappedHeight = false)
{
    const auto range = static_cast<double> (geometry.rangeDb);
    const double gain = (mappedHeight || hasGain (band.shape)) ? juce::jlimit (-range, range, band.gain) : 0.0;
    return { geometry.xOf (band.frequency), geometry.yOf (gain) };
}

} // namespace plugkit::ui::eq
