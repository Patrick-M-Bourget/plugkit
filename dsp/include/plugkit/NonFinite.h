#pragma once

// New in plugkit, lifted from comp1's Engine (sanitisedInput, comp1 at 3264910), where an input sample that isn't
// finite plays as silence.

#include "AudioBlock.h"

#include <cmath>

namespace plugkit
{

// Silences each sample that isn't finite (NaN, or infinity either way), in place, and says how many it silenced. A
// host can hand a plugin such a sample, and once one reaches a filter's state, a detector or a feedback loop, every
// sample after it is NaN too, or a Gain Reduction holds forever. So an Engine silences its input with this before
// anything reads it. Real-time safe: it neither allocates nor locks. A build with -ffast-math would assume no NaN
// and could drop the check, so plugkit and its plugins never use it.
inline int silenceNonFinite (float* samples, int count) noexcept
{
    int silenced = 0;
    for (int i = 0; i < count; ++i)
    {
        if (! std::isfinite (samples[i]))
        {
            samples[i] = 0.0f;
            ++silenced;
        }
    }
    return silenced;
}

// The same on every channel of block.
inline int silenceNonFinite (AudioBlock block) noexcept
{
    int silenced = 0;
    for (int ch = 0; ch < block.numChannels; ++ch)
        silenced += silenceNonFinite (block.channels[ch], block.numSamples);
    return silenced;
}

} // namespace plugkit
