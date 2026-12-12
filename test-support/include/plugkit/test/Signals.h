#pragma once

// New in plugkit, lifted from comp1's tests/engine/Measure.h (comp1 at 1b33045) and eq1's tests/engine/Measure.h (eq1
// at dbb1127): the signals a plugin's DSP tests drive its blocks with. Seeded noise, white and pink, the same for the
// same seed on every platform; tones, impulses and steps; steady levels; and noise bursts. Plain C++, no JUCE.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <random>
#include <vector>

namespace plugkit::test
{

// Audio as the tests hold it: one vector of samples per channel.
using Channels = std::vector<std::vector<float>>;

// A level in dB as a linear gain.
inline double gainOf (double db) { return std::pow (10.0, db / 20.0); }

// A draw in [0, 1) from random with 24 bits of resolution, the same on every platform: std::mt19937's sequence is fixed
// by the standard, and the scaling is worked out here, not by a standard distribution, whose results differ between
// standard libraries.
inline double unitDraw (std::mt19937& random)
{
    return static_cast<double> (random() >> 8) / static_cast<double> (1 << 24);
}

// A draw in [low, high) from random, the same on every platform (unitDraw).
inline double uniformDraw (std::mt19937& random, double low, double high)
{
    return low + (high - low) * unitDraw (random);
}

// Which sequence a Noise plays. portable is the same for the same seed on every platform. standardLibrary is the one
// std::uniform_real_distribution<float> (-1, 1) draws from the same std::mt19937: how the standard library turns the
// engine's numbers into floats is its own choice, so libc++, libstdc++ and Microsoft's give different sequences. It is
// for a check that compares builds on one platform and has always played that sequence, as eq1's null check does
// (eq1's tests/render/RenderScenes.h), where a new one would fail against every earlier build.
enum class NoiseSequence
{
    portable,
    standardLibrary
};

// White noise in [-1, 1), one sample a call, the same sequence for the same seed: on every platform when portable.
class Noise
{
public:
    explicit Noise (std::uint32_t seed, NoiseSequence sequence = NoiseSequence::portable)
        : random (seed), portable (sequence == NoiseSequence::portable)
    {
    }

    float operator()()
    {
        if (portable)
            return static_cast<float> (random() >> 8) / static_cast<float> (1 << 23) - 1.0f;
        return unit (random);
    }

private:
    std::mt19937 random;
    bool portable;
    std::uniform_real_distribution<float> unit { -1.0f, 1.0f };
};

// Seeded white noise in [-0.5, 0.5), channel after channel, the same for the same seed on every platform: half of
// Noise's samples, exactly.
inline Channels noise (int numChannels, int numSamples, std::uint32_t seed = 1)
{
    std::mt19937 random (seed);
    Channels channels (static_cast<std::size_t> (numChannels), std::vector<float> (static_cast<std::size_t> (numSamples)));
    for (auto& channel : channels)
        for (auto& sample : channel)
            sample = static_cast<float> (random() >> 8) / static_cast<float> (1 << 24) - 0.5f;
    return channels;
}

// Paul Kellet's three-pole pink filter, which turns white noise into pink-like noise: one per channel, its state carried
// from each sample to the next.
struct PinkFilter
{
    double b0 = 0.0, b1 = 0.0, b2 = 0.0;

    // The next pink-like sample, from the next white one, w.
    double operator() (double w)
    {
        b0 = 0.99765 * b0 + 0.0990460 * w;
        b1 = 0.96300 * b1 + 0.2965164 * w;
        b2 = 0.57000 * b2 + 1.0526913 * w;
        return b0 + b1 + b2 + 0.1848 * w;
    }
};

// The RMS level of count samples in dB.
inline double rmsDb (const float* samples, int count)
{
    double power = 0.0;
    for (int i = 0; i < count; ++i)
        power += static_cast<double> (samples[i]) * samples[i];
    return 10.0 * std::log10 (power / count);
}

// Seeded pink-like noise on each channel at an RMS level of rmsLevelDb: white noise (noise()) through a PinkFilter,
// each channel its own, the same for the same seed on every platform.
inline Channels pinkNoise (int numChannels, int numSamples, double rmsLevelDb, std::uint32_t seed = 1)
{
    auto audio = noise (numChannels, numSamples, seed);
    for (auto& channel : audio)
    {
        PinkFilter pink;
        for (auto& x : channel)
            x = static_cast<float> (pink (x));
        const auto gain = static_cast<float> (gainOf (rmsLevelDb - rmsDb (channel.data(), numSamples)));
        for (auto& x : channel)
            x *= gain;
    }
    return audio;
}

// A sine at frequency (Hz), its peak at levelDb, numSamples long, starting at phase radians.
inline std::vector<float> sine (double frequency, double levelDb, double sampleRate, int numSamples, double phase = 0.0)
{
    const double amplitude = gainOf (levelDb);
    std::vector<float> tone (static_cast<std::size_t> (numSamples));
    for (std::size_t n = 0; n < tone.size(); ++n)
        tone[n] = static_cast<float> (amplitude * std::sin (2.0 * std::numbers::pi * frequency * static_cast<double> (n) / sampleRate + phase));
    return tone;
}

// A unit impulse at sample at, numSamples long.
inline std::vector<float> impulse (int numSamples, int at = 0)
{
    std::vector<float> samples (static_cast<std::size_t> (numSamples));
    samples[static_cast<std::size_t> (at)] = 1.0f;
    return samples;
}

// A step from 0 to height at sample at, numSamples long.
inline std::vector<float> step (int numSamples, int at = 0, float height = 1.0f)
{
    std::vector<float> samples (static_cast<std::size_t> (numSamples));
    for (auto i = static_cast<std::size_t> (at); i < samples.size(); ++i)
        samples[i] = height;
    return samples;
}

// A steady peak level on each channel: channel ch a square wave whose peak reads levelsDb[ch], the same magnitude every
// sample, so a peak detector reads that level throughout.
inline Channels steadyLevels (const std::vector<double>& levelsDb, int numSamples)
{
    Channels channels;
    for (const double levelDb : levelsDb)
    {
        const auto magnitude = static_cast<float> (gainOf (levelDb));
        auto& channel = channels.emplace_back (static_cast<std::size_t> (numSamples));
        for (std::size_t i = 0; i < channel.size(); ++i)
            channel[i] = i % 2 == 0 ? magnitude : -magnitude;
    }
    return channels;
}

// The same steady peak level, levelDb, on every channel.
inline Channels steadyLevel (int numChannels, int numSamples, double levelDb)
{
    return steadyLevels (std::vector<double> (static_cast<std::size_t> (numChannels), levelDb), numSamples);
}

// A level that doesn't alternate: the same sample value, levelDb, every sample on every channel. A square wave's two
// values average out between neighbouring samples, so a block that averages them (an anti-derivative shaper) reads a
// steady level from this one.
inline Channels constantLevel (int numChannels, int numSamples, double levelDb)
{
    const auto magnitude = static_cast<float> (gainOf (levelDb));
    return Channels (static_cast<std::size_t> (numChannels), std::vector<float> (static_cast<std::size_t> (numSamples), magnitude));
}

// audio delayed by samples, the start filled with silence and the end cut off, so it keeps its length.
inline Channels delayed (const Channels& audio, int samples)
{
    auto out = audio;
    for (std::size_t ch = 0; ch < audio.size(); ++ch)
        for (std::size_t i = 0; i < audio[ch].size(); ++i)
            out[ch][i] = i < static_cast<std::size_t> (samples) ? 0.0f : audio[ch][i - static_cast<std::size_t> (samples)];
    return out;
}

// signal on the left channel and, at half its level, on the right.
inline Channels stereo (const std::vector<float>& signal)
{
    Channels audio { signal, signal };
    for (auto& sample : audio[1])
        sample *= 0.5f;
    return audio;
}

// Noise bursts: loud for the first loudSeconds of every periodSeconds and quietDb under that for the rest, so a
// dynamics block keeps moving.
struct Bursts
{
    double periodSeconds = 0.2;
    double loudSeconds = 0.1;
    double quietDb = -34.0;

    // The bursts' gain at a time in seconds: 1 while loud, quietDb under it while quiet.
    double gainAt (double seconds) const { return std::fmod (seconds, periodSeconds) < loudSeconds ? 1.0 : gainOf (quietDb); }
};

// numSamples of seeded full-scale noise bursts on each channel at sampleRate (noise() doubled, -1 to 1), offsetSeconds
// into the bursts' period: the same for the same seed on every platform.
inline Channels bursts (int numChannels,
                        int numSamples,
                        double sampleRate,
                        std::uint32_t seed = 1,
                        double offsetSeconds = 0.0,
                        const Bursts& shape = {})
{
    auto audio = noise (numChannels, numSamples, seed);
    for (auto& channel : audio)
        for (std::size_t i = 0; i < channel.size(); ++i)
            channel[i] = static_cast<float> (2.0 * channel[i] * shape.gainAt (static_cast<double> (i) / sampleRate + offsetSeconds));
    return audio;
}

} // namespace plugkit::test
