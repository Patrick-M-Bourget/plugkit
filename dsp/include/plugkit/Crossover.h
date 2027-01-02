#pragma once

// New in plugkit (plugkit#87): band splits for a multiband compressor, a split-band de-esser or multiband saturation.
// Linkwitz-Riley at 24 dB/oct: each split is two Butterworth stages (Q 1/sqrt 2) in a row, low-pass for the band
// below and high-pass for the band above, so the two meet at -6 dB in phase and sum to a second-order allpass at the
// split, (p^2 - sqrt 2 p + 1) / (p^2 + sqrt 2 p + 1). The stages are plugkit's state-variable filter (Svf.h), not a
// Biquad: a crossover is moved while playing, and the SVF, unlike a Biquad, can be swept every sample without a
// click or a blow-up. Its trapezoidal (bilinear) form keeps that identity exact after discretisation, so the bands
// sum to an allpass in the digital domain too.
//
// With more than two bands the input splits at the lowest crossover first, and what is above it at the next: band 0
// is the lowest split's low side, band 1 the next split's low side of what was above, and so on, the last band the
// highest split's high side. A band that skips a higher split passes an allpass at that split's frequency instead (the
// phase match), so every band carries the same phase and the bands sum to the product of the splits' allpasses:
// flat in magnitude, whatever the crossovers and whichever order they stand in.
//
// Each crossover frequency glides to where it is set (Smoother, glideTimeConstantSeconds), its filters worked out again
// each sample while it moves, so a moved crossover never clicks. Nothing allocates: every state is fixed-size, so
// prepare(), setFrequency(), step() and process() are safe on the audio thread. No JUCE.
//
//   crossover.prepare (sampleRate, 3);
//   crossover.setFrequency (0, 200.0);   // the split between bands 0 and 1
//   crossover.setFrequency (1, 3000.0);  // between bands 1 and 2
//   for each sample:
//       crossover.step();                // the glides, once a sample for every channel
//       for each channel c:
//           const auto bands = crossover.process (c, input[c]);  // bands[0 .. bands() - 1]

#include "Smoother.h"
#include "Svf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace plugkit
{

class Crossover
{
public:
    static constexpr int maxBands = 4, maxSplits = maxBands - 1, maxChannels = 2;
    // A split's Q: Butterworth, so two in a row are Linkwitz-Riley.
    static constexpr double butterworthQ = 1.0 / std::numbers::sqrt2;
    // The lowest and highest a crossover can stand, the highest as a share of the sample rate.
    static constexpr double lowestFrequency = 10.0, highestShare = 0.45;

    using Bands = std::array<double, maxBands>;

    // bands from 2 to maxBands. The crossovers keep where they were set (at their defaults, spread over the octaves
    // from 100 Hz up, if never set), arrive there at once, and every filter starts clear.
    void prepare (double newSampleRate, int bandCount)
    {
        sampleRate = newSampleRate;
        count = std::clamp (bandCount, 2, maxBands);
        for (int i = 0; i < maxSplits; ++i)
        {
            auto& s = splits[static_cast<std::size_t> (i)];
            s.glide.configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
            s.glide.reset (clamped (s.target));
            s.coefficients = svf (SvfShape::allPass, s.glide.value(), butterworthQ, 0.0, sampleRate);
        }
        reset();
    }

    // Clears every filter's state, as at the start of playback.
    void reset()
    {
        for (auto& channel : channels)
            channel = {};
    }

    int bands() const { return count; }
    int splitCount() const { return count - 1; }

    // Sets crossover split (0 for the lowest) to glide to hz, clamped to [lowestFrequency, highestShare * rate].
    void setFrequency (int split, double hz)
    {
        if (std::isnan (hz))
            return;
        auto& s = splits[static_cast<std::size_t> (std::clamp (split, 0, maxSplits - 1))];
        s.target = hz;
        s.glide.setTarget (clamped (hz));
    }
    // The same, there at once (a session loading, not playing).
    void setFrequencyNow (int split, double hz)
    {
        if (std::isnan (hz))
            return;
        setFrequency (split, hz);
        auto& s = splits[static_cast<std::size_t> (std::clamp (split, 0, maxSplits - 1))];
        s.glide.reset (clamped (hz));
        s.coefficients = svf (SvfShape::allPass, s.glide.value(), butterworthQ, 0.0, sampleRate);
    }
    // Where crossover split stands now, mid-glide or arrived.
    double frequency (int split) const { return splits[static_cast<std::size_t> (std::clamp (split, 0, maxSplits - 1))].glide.value(); }

    // Moves every gliding crossover one sample on: once a sample, before that sample's channels go through process().
    void step()
    {
        for (int i = 0; i < splitCount(); ++i)
        {
            auto& s = splits[static_cast<std::size_t> (i)];
            if (! s.glide.isSettled())
            {
                s.glide.next();
                s.coefficients = svf (SvfShape::allPass, s.glide.value(), butterworthQ, 0.0, sampleRate);
            }
        }
    }

    // One sample of channel (0 or 1) split into bands; bands past bands() are 0. They sum to the input through an
    // allpass.
    Bands process (int channel, double x)
    {
        auto& state = channels[static_cast<std::size_t> (std::clamp (channel, 0, maxChannels - 1))];
        Bands out {};
        double rest = x;
        for (int i = 0; i < splitCount(); ++i)
        {
            const auto& c = splits[static_cast<std::size_t> (i)].coefficients;
            auto& split = state.splits[static_cast<std::size_t> (i)];
            // The shared first Butterworth stage gives both sides; each side has its own second stage.
            const auto first = split.first.step (c, rest);
            out[static_cast<std::size_t> (i)] = split.lowSecond.step (c, first.lowPass).lowPass;
            rest = split.highSecond.step (c, first.highPass).highPass;
        }
        out[static_cast<std::size_t> (splitCount())] = rest;
        // The phase match: each band below a split it skipped passes that split's allpass.
        for (int band = 0; band < splitCount() - 1; ++band)
            for (int skipped = band + 1; skipped < splitCount(); ++skipped)
            {
                const auto& c = splits[static_cast<std::size_t> (skipped)].coefficients;
                auto& allPass = state.matches[static_cast<std::size_t> (band)][static_cast<std::size_t> (skipped)];
                out[static_cast<std::size_t> (band)] = allPass.process (c, out[static_cast<std::size_t> (band)]);
            }
        return out;
    }

private:
    double clamped (double hz) const { return std::clamp (hz, lowestFrequency, highestShare * sampleRate); }

    struct Split
    {
        double target = 0.0;
        Smoother glide;
        SvfCoefficients coefficients;
    };

    struct SplitState
    {
        SvfState first, lowSecond, highSecond;
    };

    struct Channel
    {
        std::array<SplitState, maxSplits> splits {};
        // matches[band][split]: band's allpass at a higher split it skipped.
        std::array<std::array<SvfState, maxSplits>, maxSplits> matches {};
    };

    static std::array<Split, maxSplits> defaultSplits()
    {
        std::array<Split, maxSplits> s {};
        double hz = 100.0;
        for (auto& split : s)
        {
            split.target = hz;
            hz *= 8.0; // 100 Hz, 800 Hz, 6.4 kHz
        }
        return s;
    }

    double sampleRate = 48000.0;
    int count = 2;
    std::array<Split, maxSplits> splits = defaultSplits();
    std::array<Channel, maxChannels> channels {};
};

} // namespace plugkit
