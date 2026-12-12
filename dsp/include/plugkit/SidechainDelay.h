#pragma once

// New in plugkit, lifted from comp1's engine/src/SidechainDelay.h (comp1 at 754016a), unchanged but for its flag's
// name: highQuality there, delayed here, since a plugin delays its audio for reasons of its own (comp1's High Quality).
//
// The Sidechain's piece delayed, while the audio a stage listens beside is, by as much as that audio has been, so
// External detection keeps the timing Internal detection has. Its delay is fed delayed or not, with silence when
// nothing is connected, so a switch or a connection starts from the latest of it.

#include "plugkit/AudioBlock.h"
#include "plugkit/DelayLine.h"
#include "plugkit/RunGrid.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace plugkit::dynamics
{

class SidechainDelay
{
public:
    // Allocates for a stereo Sidechain delayed by length samples, in pieces of up to a run.
    void prepare (int length)
    {
        delay.prepare (2, length);
        silence.assign (static_cast<std::size_t> (plugkit::runSamples), 0.0f);
        for (std::size_t ch = 0; ch < storage.size(); ++ch)
        {
            storage[ch].assign (static_cast<std::size_t> (plugkit::runSamples), 0.0f);
            pointers[ch] = storage[ch].data();
            constPointers[ch] = storage[ch].data();
        }
    }

    // The Sidechain's piece (or none) of numSamples samples as heard: delayed by the length, or as it is. What it returns
    // holds until the next process().
    const ConstAudioBlock* process (const ConstAudioBlock* sidechainPiece, int numSamples, bool delayed)
    {
        std::array<const float*, 2> in {};
        for (std::size_t ch = 0; ch < in.size(); ++ch)
            in[ch] = sidechainPiece == nullptr ? silence.data()
                                               : sidechainPiece->channels[std::min (static_cast<int> (ch), sidechainPiece->numChannels - 1)];
        if (! delayed)
        {
            delay.write ({ in.data(), 2, numSamples });
            return sidechainPiece;
        }
        delay.process ({ in.data(), 2, numSamples }, { pointers.data(), 2, numSamples }, delay.getLength());
        if (sidechainPiece == nullptr)
            return nullptr;
        heard = { constPointers.data(), sidechainPiece->numChannels, numSamples };
        return &heard;
    }

private:
    DelayLine delay;
    std::array<std::vector<float>, 2> storage; // the Sidechain's piece, delayed, or silence
    std::array<float*, 2> pointers {};
    std::array<const float*, 2> constPointers {};
    ConstAudioBlock heard;
    std::vector<float> silence; // a run of it, for when nothing is connected
};

} // namespace plugkit::dynamics
