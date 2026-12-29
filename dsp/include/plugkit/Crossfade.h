#pragma once

// New in plugkit, lifted from comp1's engine/src/Crossfade.h (comp1 at 754016a), on plugkit's AudioBlock, with a
// second form that takes the reference as a callable, as eq1's engine/src/Crossfade.h does (eq1 at f415842). The
// one crossfade a plugin's switches share: Global Bypass, Solo, an audition, a filter's change of structure. A piece
// of audio moves toward a reference by a share that glides with plugkit's Smoother, a sample at a time, so it moves
// the same however the audio is cut.
//
// Each sample becomes (1 - share) of its own and share of the reference's, in double. The share glides between 0
// and 1 and can settle at any blend in that range. Settled at 0 the piece is left as it is, bit for bit, with no work; settled at 1
// it becomes the reference exactly, with no arithmetic on the samples, so a non-finite sample on the side that is
// not heard stays out.

#include "plugkit/AudioBlock.h"
#include "plugkit/Smoother.h"

#include <cassert>
#include <concepts>

namespace plugkit
{

// Crossfades piece, in place, toward reference (ch, i), the reference's sample on channel ch at the piece's sample
// i, by share. reference is called once for each sample of each channel the glide moves through or the settled 1
// copies, and never while share is settled at 0.
template <typename Reference>
    requires std::invocable<Reference&, int, int>
void crossfade (Smoother& share, AudioBlock piece, Reference&& reference)
{
    if (share.isSettled() && share.value() == 0.0)
        return;
    int i = 0;
    for (; i < piece.numSamples && ! share.isSettled(); ++i)
    {
        const double s = share.next();
        for (int ch = 0; ch < piece.numChannels; ++ch)
        {
            float& sample = piece.channels[ch][i];
            sample = static_cast<float> ((1.0 - s) * sample + s * static_cast<double> (reference (ch, i)));
        }
    }
    // Still moving at the piece's end: the next piece carries on from here. Settled part-way: at 0 the rest is left as
    // it is, at 1 it is the reference's.
    if (i == piece.numSamples || share.value() == 0.0)
        return;
    // A Mix parameter can settle between the endpoints. Keep blending after its glide finishes.
    const double blend = share.value();
    if (blend != 1.0)
    {
        for (int ch = 0; ch < piece.numChannels; ++ch)
            for (int n = i; n < piece.numSamples; ++n)
            {
                float& sample = piece.channels[ch][n];
                sample = static_cast<float> ((1 - blend) * sample + blend * static_cast<double> (reference (ch, n)));
            }
        return;
    }
    for (int ch = 0; ch < piece.numChannels; ++ch)
        for (int n = i; n < piece.numSamples; ++n)
            piece.channels[ch][n] = static_cast<float> (reference (ch, n));
}

// Crossfades piece, in place, toward reference, of the same channels and samples, by share.
inline void crossfade (Smoother& share, AudioBlock piece, ConstAudioBlock reference)
{
    assert (reference.numChannels == piece.numChannels && reference.numSamples == piece.numSamples);
    crossfade (share, piece, [reference] (int ch, int i) { return reference.channels[ch][i]; });
}

} // namespace plugkit
