#pragma once

// An EQ of up to maxBands Bands in series on the run grid, for a plugin that EQs a signal with eq1's Bands and nothing
// between them. It is what eq1's Engine does with its Bands (eq1 at d715e43, Engine::process): the block cut into
// pieces at the grid's run ends, every Band over each piece in turn, and a non-finite sample played as 0. A plugin
// that runs something between the Bands within a run (eq1's detectors) drives Band itself instead.

#include "plugkit/Band.h"
#include "plugkit/RunGrid.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace plugkit
{

template <size_t maxBands>
class BandEq
{
public:
    static constexpr size_t numBands = maxBands;

    // Allocates. Every Band starts out of use, and the grid starts a new run.
    void prepare (double sampleRate, int numChannels)
    {
        for (auto& band : bands)
            band.prepare (sampleRate, numChannels);
        pieceChannels.assign (static_cast<size_t> (std::max (numChannels, 0)), nullptr);
        run = 0;
        position = 0;
    }

    // Band index's settings (0 to maxBands - 1), gliding unless snap. Audio thread, between blocks.
    void setSettings (size_t index, const BandSettings& settings, bool snap = false) { bands[index].setSettings (settings, snap); }

    // Processes numSamples of numChannels (at most prepare's) in place, through every Band in turn.
    void process (float* const* channels, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, static_cast<int> (pieceChannels.size()));
        for (int start = 0, count = 0; start < numSamples; start += count)
        {
            count = std::min (runSamples - position, numSamples - start);
            for (int ch = 0; ch < numChannels; ++ch)
                pieceChannels[static_cast<size_t> (ch)] = channels[ch] + start;
            for (auto& band : bands)
                band.process (pieceChannels.data(), numChannels, run, position, count);
            // Whatever a non-finite input made in a Band's state plays as 0; that Band starts afresh at the next run.
            for (int ch = 0; ch < numChannels; ++ch)
                for (float& sample : std::span (pieceChannels[static_cast<size_t> (ch)], static_cast<size_t> (count)))
                    sample = std::isfinite (sample) ? sample : 0.0f;
            position += count;
            if (position == runSamples)
            {
                position = 0;
                ++run;
            }
        }
    }

    // Band index, for its Live Gain (liveGainDb) or a dynamic offset (setDynamicOffset).
    Band& band (size_t index) { return bands[index]; }
    const Band& band (size_t index) const { return bands[index]; }

private:
    std::array<Band, maxBands> bands;
    std::vector<float*> pieceChannels;
    std::uint64_t run = 0;
    int position = 0;
};

} // namespace plugkit
