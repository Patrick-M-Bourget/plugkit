#pragma once

// New in plugkit, for limiter1's Dither and Noise shaping (#217): the last stage before a plugin's output, which
// rounds the audio to a word length with TPDF dither and, if asked, moves the noise away from where the ear hears it
// most.
//
// Each sample is rounded to the word length's grid (16 bit: steps of 2^-15 of full scale; 24 bit: 2^-23) after TPDF
// dither of ±1 step is added, so the error is noise of a fixed level that never follows the music. Noise shaping
// feeds the error back through a short filter (error feedback), so the noise the output carries is the error through
// 1 - H(z): Flat feeds nothing back, a flat floor of one half-step RMS (-96.3 dBFS at 16 bit); Light and Strong put a
// pair of zeros near 3.5 kHz, where the ear is most sensitive, at radius 0.7 and 0.95, which lowers the noise there and
// raises it toward Nyquist, where it is heard least. The total noise grows as it moves (by about 4.5 and 6.7 dB at 48 kHz).
//
// Off passes every sample through bit for bit. The random source is per channel and seeded, so a render repeats.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace plugkit
{

class Dither
{
public:
    enum class Depth
    {
        off,
        bits16,
        bits24
    };
    enum class Shaping
    {
        flat,
        light,
        strong
    };

    // Where Light and Strong lower the noise most, and how deep: their zeros' frequency and radius.
    static constexpr double shapingNotchHz = 3500.0;
    static constexpr double lightRadius = 0.7, strongRadius = 0.95;

    // One step of depth's grid, of full scale (0 when Off).
    static double stepOf (Depth depth) { return depth == Depth::bits16 ? std::ldexp (1.0, -15) : depth == Depth::bits24 ? std::ldexp (1.0, -23) : 0.0; }

    // Allocates for numChannels channels at sampleRate, with each channel's random source seeded from seed.
    void prepare (double sampleRate, int numChannels, std::uint32_t seed = 1)
    {
        rate = sampleRate;
        baseSeed = seed;
        channels.assign (static_cast<std::size_t> (std::max (numChannels, 0)), {});
        designShaping();
        reset();
    }

    // Clears each channel's error history and starts its random source again from its seed.
    void reset()
    {
        for (std::size_t ch = 0; ch < channels.size(); ++ch)
        {
            channels[ch].errors = {};
            channels[ch].random = baseSeed * 2654435761u + static_cast<std::uint32_t> (ch) * 40503u + 1u;
            if (channels[ch].random == 0)
                channels[ch].random = 1;
        }
    }

    // Takes a word length and a noise shaping at the next sample. A change clears the error history.
    void set (Depth newDepth, Shaping newShaping)
    {
        if (newDepth == depth && newShaping == shaping)
            return;
        depth = newDepth;
        shaping = newShaping;
        designShaping();
        for (auto& c : channels)
            c.errors = {};
    }

    Depth getDepth() const { return depth; }
    Shaping getShaping() const { return shaping; }

    // The error filter's taps: the output's noise is the error through 1 - h1 z^-1 - h2 z^-2.
    std::array<double, 2> shapingTaps() const { return taps; }

    // Dithers numSamples of numChannels channels in place. Never allocates.
    template <typename Sample>
    void process (Sample* const* audio, int numChannels, int numSamples)
    {
        if (depth == Depth::off)
            return;
        const double step = stepOf (depth);
        const int count = std::min (numChannels, static_cast<int> (channels.size()));
        for (int ch = 0; ch < count; ++ch)
        {
            auto& c = channels[static_cast<std::size_t> (ch)];
            Sample* samples = audio[ch];
            for (int i = 0; i < numSamples; ++i)
            {
                const double x = static_cast<double> (samples[i]);
                const double v = x - taps[0] * c.errors[0] - taps[1] * c.errors[1];
                const double tpdf = (uniform (c.random) - uniform (c.random)) * step;
                const double y = std::clamp (std::nearbyint ((v + tpdf) / step) * step, -1.0, 1.0 - step);
                c.errors[1] = c.errors[0];
                c.errors[0] = y - v;
                samples[i] = static_cast<Sample> (y);
            }
        }
    }

private:
    struct Channel
    {
        std::array<double, 2> errors {}; // the last two errors, newest first
        std::uint32_t random = 1;
    };

    // xorshift32, to a uniform draw in [0, 1).
    static double uniform (std::uint32_t& state)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double> (state) * (1.0 / 4294967296.0);
    }

    void designShaping()
    {
        if (shaping == Shaping::flat)
        {
            taps = { 0.0, 0.0 };
            return;
        }
        const double r = shaping == Shaping::light ? lightRadius : strongRadius;
        const double w = 2.0 * std::numbers::pi * std::min (shapingNotchHz, 0.45 * rate) / rate;
        taps = { 2.0 * r * std::cos (w), -r * r };
    }

    double rate = 48000.0;
    std::uint32_t baseSeed = 1;
    Depth depth = Depth::off;
    Shaping shaping = Shaping::light;
    std::array<double, 2> taps {};
    std::vector<Channel> channels;
};

} // namespace plugkit
