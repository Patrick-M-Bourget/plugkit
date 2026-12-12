#pragma once

// New in plugkit, lifted from comp1's engine/include/comp1/Engine.h (comp1 at fb13add): its AudioBlock and
// ConstAudioBlock, unchanged, so a plugin's Engine and plugkit's sections pass a piece of audio the same way.

namespace plugkit
{

// A piece of audio to change in place: numChannels channels of numSamples samples each.
struct AudioBlock
{
    float* const* channels = nullptr;
    int numChannels = 0;
    int numSamples = 0;
};

// A piece of audio to read.
struct ConstAudioBlock
{
    const float* const* channels = nullptr;
    int numChannels = 0;
    int numSamples = 0;
};

} // namespace plugkit
