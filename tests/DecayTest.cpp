// New in plugkit: the tests of test_support's tail readings (plugkit/test/Decay.h), each against a signal with a known
// answer: exponential decays of known RT60, noise and impulse trains of known echo density, a tail of known length,
// and the tail scene's shape.

#include "plugkit/test/Decay.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

using namespace plugkit;

namespace
{
// Gaussian noise, seeded, by Box-Muller from test::unitDraw.
std::vector<float> gaussianNoise (int count, std::uint32_t seed, double deviation = 0.25)
{
    std::mt19937 random (seed);
    std::vector<float> samples (static_cast<std::size_t> (count));
    for (auto& sample : samples)
    {
        const double u = std::max (test::unitDraw (random), 1.0e-300);
        const double v = test::unitDraw (random);
        sample = static_cast<float> (deviation * std::sqrt (-2.0 * std::log (u)) * std::cos (2.0 * std::numbers::pi * v));
    }
    return samples;
}

// Amplitude falls 60 dB in rt60 seconds: 10^(-3 t / rt60).
double decayGain (double seconds, double rt60) { return std::pow (10.0, -3.0 * seconds / rt60); }
} // namespace

TEST_CASE ("Energy decay: starts at 0 dB and only falls")
{
    auto response = gaussianNoise (48000, 2);
    for (std::size_t n = 0; n < response.size(); ++n)
        response[n] = static_cast<float> (response[n] * decayGain (static_cast<double> (n) / 48000.0, 0.5));
    const auto curve = test::energyDecayDb (response);
    CHECK (curve.front() == 0.0);
    CHECK (std::is_sorted (curve.rbegin(), curve.rend()));
    CHECK (test::energyDecayDb (std::vector<float> (100, 0.0f)).front() == -std::numeric_limits<double>::infinity());
}

TEST_CASE ("RT60: an exact exponential decay reads its RT60")
{
    // A decaying exponential's energy decay curve is the same straight line as the decay itself.
    for (const double sampleRate : { 44100.0, 96000.0 })
        for (const double rt60 : { 0.1, 0.8, 3.0 })
        {
            std::vector<float> response (static_cast<std::size_t> (2.5 * rt60 * sampleRate));
            for (std::size_t n = 0; n < response.size(); ++n)
                response[n] = static_cast<float> (decayGain (static_cast<double> (n) / sampleRate, rt60));
            INFO ("fs " << sampleRate << ", RT60 " << rt60);
            CHECK (std::abs (test::rt60 (response, sampleRate) / rt60 - 1.0) < 1.0e-4);
        }
}

TEST_CASE ("RT60: exponentially decaying noise reads its RT60")
{
    for (const double rt60 : { 0.3, 1.0, 2.5 })
        for (const std::uint32_t seed : { 1u, 2u, 3u })
        {
            const double sampleRate = 48000.0;
            auto response = gaussianNoise (static_cast<int> (2.0 * rt60 * sampleRate), seed);
            for (std::size_t n = 0; n < response.size(); ++n)
                response[n] = static_cast<float> (response[n] * decayGain (static_cast<double> (n) / sampleRate, rt60));
            INFO ("RT60 " << rt60 << ", seed " << seed);
            CHECK (std::abs (test::rt60 (response, sampleRate) / rt60 - 1.0) < 0.03);
        }
}

TEST_CASE ("RT60: a response cut off before it decays reads NaN")
{
    // A decay of 10 s cut off after 0.1 s: its energy decay curve only falls past -35 dB in its last samples, where the
    // cut makes it plunge, and never reaches -45 dB, so there is no decay to read.
    std::vector<float> response (4800);
    for (std::size_t n = 0; n < response.size(); ++n)
        response[n] = static_cast<float> (decayGain (static_cast<double> (n) / 48000.0, 10.0));
    CHECK (std::isnan (test::rt60 (response, 48000.0)));
    CHECK (std::isnan (test::rt60 (std::vector<float> (100, 0.0f), 48000.0)));
}

TEST_CASE ("Echo density: Gaussian noise reads about 1")
{
    const auto noise = gaussianNoise (480000, 5);
    const auto density = test::echoDensity (noise, 48000.0);
    REQUIRE (density.size() == 500); // 10 s of 20 ms windows
    double sum = 0.0;
    for (const double d : density)
        sum += d;
    CHECK (std::abs (sum / static_cast<double> (density.size()) - 1.0) < 0.01);
}

TEST_CASE ("Echo density: an impulse train reads its density exactly")
{
    const double gaussianFraction = std::erfc (1.0 / std::sqrt (2.0));
    for (const int perWindow : { 1, 4, 30, 200 })
    {
        // 960 samples to a 20 ms window at 48 kHz; impulses of alternating sign, evenly spread.
        std::vector<float> train (960 * 10);
        for (int i = 0; i < perWindow * 10; ++i)
            train[static_cast<std::size_t> (i * 960 / perWindow)] = i % 2 == 0 ? 0.5f : -0.5f;
        const auto density = test::echoDensity (train, 48000.0);
        REQUIRE (density.size() == 10);
        for (const double d : density)
        {
            INFO (perWindow << " to a window");
            CHECK (std::abs (d - perWindow / 960.0 / gaussianFraction) < 1.0e-12);
        }
    }
    CHECK (test::echoDensity (std::vector<float> (960, 0.0f), 48000.0) == std::vector<double> { 0.0 });
}

TEST_CASE ("Silent after the tail: finds where a tail ends")
{
    // A tail at -60 dBFS for 5000 samples, then at -140 dBFS to sample 9000, then exact silence.
    std::vector<float> tail (20000, 0.0f);
    for (std::size_t n = 0; n < 9000; ++n)
        tail[n] = n < 5000 ? 1.0e-3f : -1.0e-7f;
    CHECK (test::silentFrom (tail) == 5000);
    CHECK (test::silentFrom (tail, -160.0) == 9000);
    CHECK (test::silentFrom (tail, -40.0) == 0);
    CHECK (test::silentFrom (std::vector<float> (10, 0.0f)) == 0);
    CHECK (test::silentFrom (std::vector<float> (10, 1.0f)) == 10);

    const test::Channels stereo { std::vector<float> (20000, 0.0f), tail };
    CHECK (test::silentFrom (stereo) == 5000);
    CHECK (test::silentAfter (stereo, 5000));
    CHECK (! test::silentAfter (stereo, 4999));
}

TEST_CASE ("Tail scene: a full-scale burst, then exact silence")
{
    const auto scene = test::tailScene (2, 48000.0, 0.5, 2.0, 7);
    REQUIRE (scene.size() == 2);
    for (const auto& channel : scene)
    {
        REQUIRE (channel.size() == 120000);
        CHECK (test::silentFrom (channel, -300.0) <= 24000);
        CHECK (std::all_of (channel.begin() + 24000, channel.end(), [] (float x) { return x == 0.0f; }));
        const auto loudest = *std::max_element (channel.begin(), channel.begin() + 24000, [] (float a, float b) { return std::abs (a) < std::abs (b); });
        CHECK (std::abs (loudest) > 0.99f);
        CHECK (std::abs (loudest) <= 1.0f);
    }
    CHECK (scene[0] != scene[1]);
    CHECK (scene == test::tailScene (2, 48000.0, 0.5, 2.0, 7));
}
