#pragma once

// New in plugkit, lifted from comp1's engine/src/DryWet.h (comp1 at 754016a), on plugkit's AudioBlock and DelayLine,
// with the Wet path's delay taken at prepare() where comp1 works it out from its Latency (wetPathLatencySamples in
// High Quality), and its Processing Mode a flag, delayed or not.
//
// The Dry path and the Dry/Wet sum. The input is copied as the Dry path before the Wet path touches it, delayed by
// exactly what the Wet path delays it by up to the sum, then summed with the Wet path as Dry × Dry level + Wet × Wet
// level. Both levels glide with plugkit's Smoother, a sample at a time, at the sum, so a Dry change and a Wet change
// from the same host block are heard at the same output sample, and a change, Host Automation included, is
// click-free and the same at every host block size. Settled at Off (-inf dB) a path contributes exactly nothing;
// settled at 0 dB it passes bit for bit, so with nothing in the Wet path but its delay, Dry plus Wet nulls exactly
// against the input.

#include "plugkit/AudioBlock.h"
#include "plugkit/DelayLine.h"
#include "plugkit/Smoother.h"
#include "plugkit/Units.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <vector>

namespace plugkit
{

class DryWet
{
public:
    // Allocates for up to numChannels channels of up to maxSamples samples a piece, with the Dry path delayed by
    // delaySamples when the Wet path is.
    void prepare (double sampleRate, int numChannels, int maxSamples, int delaySamples)
    {
        for (auto* level : { &dry, &wet })
            level->configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
        dry.reset (0.0);
        wet.reset (1.0);
        const auto channels = static_cast<std::size_t> (std::max (numChannels, 0));
        storage.assign (channels, std::vector<float> (static_cast<std::size_t> (std::max (maxSamples, 0))));
        pointers.assign (channels, nullptr);
        for (std::size_t ch = 0; ch < channels; ++ch)
            pointers[ch] = storage[ch].data();
        delay.prepare (numChannels, delaySamples);
    }

    // Dry and Wet in dB, -inf for Off. With snap, they take effect at once instead of gliding.
    void setLevels (double dryDb, double wetDb, bool snap)
    {
        glideTo (dry, decibelsToGain (dryDb), snap);
        glideTo (wet, decibelsToGain (wetDb), snap);
    }

    // Copies input, a piece of at most the prepared channels and samples, as the Dry path: delayed by the prepared
    // delay when the Wet path is, else not at all. With positive latency the delay stays fed in both modes,
    // so switching to the delayed Wet path uses the latest audio.
    void split (ConstAudioBlock input, bool delayed)
    {
        assert (input.numChannels <= static_cast<int> (pointers.size()) && (pointers.empty() || input.numSamples <= static_cast<int> (storage.front().size())));
        const AudioBlock copy { pointers.data(), input.numChannels, input.numSamples };
        // With zero prepared latency both choices are a copy. No future
        // split can need delay history until prepare() resets the line.
        if (delay.getLength() > 0)
        {
            if (delayed)
            {
                delay.process (input, copy, delay.getLength());
                return;
            }
            delay.write (input);
        }
        for (int ch = 0; ch < input.numChannels; ++ch)
            std::copy_n (input.channels[ch], input.numSamples, copy.channels[ch]);
    }

    // Sums the Dry path split from the same piece into the Wet path's piece, in place.
    void sum (AudioBlock audio)
    {
        // Wet at 0 dB and Dry at Off, settled: the Wet path plays as it is, bit for bit, with no work.
        if (wet.isSettled() && wet.value() == 1.0 && dry.isSettled() && dry.value() == 0.0)
            return;
        // With constant levels each channel can be mixed in one contiguous pass.
        if (wet.isSettled() && dry.isSettled())
        {
            const double w = wet.value(), d = dry.value();
            for (int ch = 0; ch < audio.numChannels; ++ch)
            {
                float* samples = audio.channels[ch];
                const float* original = pointers[static_cast<std::size_t> (ch)];
                for (int i = 0; i < audio.numSamples; ++i)
                    samples[i] = static_cast<float> (w * samples[i] + d * original[i]);
            }
            return;
        }
        for (int i = 0; i < audio.numSamples; ++i)
        {
            const double d = dry.isSettled() ? dry.value() : dry.next();
            const double w = wet.isSettled() ? wet.value() : wet.next();
            for (int ch = 0; ch < audio.numChannels; ++ch)
            {
                float& sample = audio.channels[ch][i];
                sample = static_cast<float> (w * sample + d * pointers[static_cast<std::size_t> (ch)][i]);
            }
        }
    }

private:
    static void glideTo (Smoother& level, double gain, bool snap)
    {
        if (snap)
            level.reset (gain);
        else
            level.setTarget (gain);
    }

    Smoother dry, wet;                       // each a gain, 0 at Off
    std::vector<std::vector<float>> storage; // per channel, the Dry path's piece
    std::vector<float*> pointers;            // per channel, into storage
    DelayLine delay;                         // the Wet path's delay, per channel
};

} // namespace plugkit
