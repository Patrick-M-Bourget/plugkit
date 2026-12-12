// New in plugkit: the tests of test_support's signals (plugkit/test/Signals.h), which every plugin's DSP tests drive
// their blocks with.

#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <random>
#include <vector>

using namespace plugkit;

TEST_CASE ("Seeded noise is the same on every platform")
{
    // std::mt19937's outputs are fixed by the standard: its first for seed 1 is 1791095845, and its 10000th for the
    // default seed is 4123659995. The samples are worked out from them here as the header does, so these values hold
    // wherever the test runs; CI runs it on macOS and Windows.
    std::mt19937 standard;
    standard.discard (9999);
    REQUIRE (standard() == 4123659995u);

    const auto white = test::noise (2, 4096, 1);
    CHECK (white[0][0] == static_cast<float> (1791095845u >> 8) / static_cast<float> (1 << 24) - 0.5f);
    CHECK (white[0][0] == -0.082978010177612305f);

    // The whole of both channels, summed in double, pins every sample and its place in the sequence: the second
    // channel carries on where the first stops. Each sample is a multiple of 2^-24 under 0.5, so both sums are exact
    // in double, in any order.
    double sum = 0.0, weighted = 0.0;
    for (const auto& channel : white)
        for (std::size_t i = 0; i < channel.size(); ++i)
        {
            sum += channel[i];
            weighted += channel[i] * static_cast<double> (i % 97);
        }
    CHECK (sum == 4.9530894160270691);
    CHECK (weighted == 1271.2701286673546);
}

TEST_CASE ("Seeded noise repeats for a seed, differs between seeds and stays in its range")
{
    const auto seed = GENERATE (1u, 2u, 12345u);
    const auto a = test::noise (2, 10000, seed), b = test::noise (2, 10000, seed), other = test::noise (2, 10000, seed + 1);
    CHECK (a == b);
    CHECK (a != other);
    CHECK (a[0] != a[1]);

    test::Noise samples (seed);
    for (const auto& channel : a)
        for (const float x : channel)
        {
            REQUIRE (x >= -0.5f);
            REQUIRE (x < 0.5f);
            // Noise's samples are noise()'s doubled, exactly.
            REQUIRE (samples() == 2.0f * x);
        }

    std::mt19937 random (seed);
    for (int i = 0; i < 10000; ++i)
    {
        const double u = test::unitDraw (random);
        REQUIRE (u >= 0.0);
        REQUIRE (u < 1.0);
        const double v = test::uniformDraw (random, -3.0, 5.0);
        REQUIRE (v >= -3.0);
        REQUIRE (v < 5.0);
    }
}

TEST_CASE ("Noise's standard-library sequence is std::uniform_real_distribution's, and portable is the default")
{
    const auto seed = GENERATE (1u, 2u, 12345u);
    std::mt19937 random (seed);
    std::uniform_real_distribution<float> unit { -1.0f, 1.0f };
    test::Noise standardLibrary (seed, test::NoiseSequence::standardLibrary);
    test::Noise portable (seed, test::NoiseSequence::portable), byDefault (seed);
    for (int i = 0; i < 10000; ++i)
    {
        const float x = standardLibrary();
        REQUIRE (x == unit (random));
        REQUIRE (x >= -1.0f);
        REQUIRE (x < 1.0f);
        REQUIRE (portable() == byDefault());
    }
}

TEST_CASE ("White noise is flat and pink noise falls 3 dB an octave, each at the level asked for")
{
    constexpr int length = 1 << 18;
    const auto pink = test::pinkNoise (2, length, -20.0, 7);
    for (const auto& channel : pink)
        CHECK (std::abs (test::rmsDb (channel.data(), length) - -20.0) < 1.0e-4);
    CHECK (pink[0] != pink[1]);

    // A white noise sample's power is a third of its peak's squared: -0.5 to 0.5 is 1/12, about -10.8 dB.
    const auto white = test::noise (1, length, 3);
    CHECK (std::abs (test::rmsDb (white[0].data(), length) - 10.0 * std::log10 (1.0 / 12.0)) < 0.05);

    // Pink: the power in an octave band is the same in every octave, so a band's power per bin falls 3 dB an octave.
    // Read by a direct DFT at 64 frequencies across each of two octaves, 300 to 600 Hz and 2.4 to 4.8 kHz at 48 kHz,
    // three octaves apart: about 9 dB between them.
    const auto bandPower = [&] (double low) {
        double power = 0.0;
        for (int k = 0; k < 64; ++k)
        {
            const double w = 2.0 * std::numbers::pi * low * std::pow (2.0, k / 64.0) / 48000.0;
            const std::complex<double> turn = std::polar (1.0, -w);
            std::complex<double> rotation = 1.0, sum = 0.0;
            for (const float x : pink[0])
            {
                sum += static_cast<double> (x) * rotation;
                rotation *= turn;
            }
            power += std::norm (sum);
        }
        return 10.0 * std::log10 (power);
    };
    CHECK (std::abs (bandPower (300.0) - bandPower (2400.0) - 9.03) < 1.5);
}

TEST_CASE ("Tones, impulses, steps and steady levels are what they say")
{
    const auto tone = test::sine (1000.0, -6.0, 48000.0, 480);
    CHECK (tone[0] == 0.0f);
    // A quarter cycle in, 12 samples at 48 kHz, the peak.
    CHECK (std::abs (tone[12] - static_cast<float> (test::gainOf (-6.0))) < 1.0e-6f);
    CHECK (std::abs (test::sine (1000.0, 0.0, 48000.0, 1, std::numbers::pi / 2.0)[0] - 1.0f) < 1.0e-7f);

    const auto click = test::impulse (16, 3);
    CHECK (std::count (click.begin(), click.end(), 1.0f) == 1);
    CHECK (click[3] == 1.0f);

    const auto rise = test::step (16, 4, 0.5f);
    CHECK (std::all_of (rise.begin(), rise.begin() + 4, [] (float x) { return x == 0.0f; }));
    CHECK (std::all_of (rise.begin() + 4, rise.end(), [] (float x) { return x == 0.5f; }));

    const auto levels = test::steadyLevels ({ -6.0, -12.0 }, 64);
    for (std::size_t ch = 0; ch < levels.size(); ++ch)
        for (std::size_t i = 0; i < levels[ch].size(); ++i)
        {
            REQUIRE (std::abs (std::abs (levels[ch][i]) - static_cast<float> (test::gainOf (ch == 0 ? -6.0 : -12.0))) == 0.0f);
            REQUIRE ((levels[ch][i] > 0.0f) == (i % 2 == 0));
        }
    CHECK (test::steadyLevel (3, 8, -6.0) == test::Channels (3, std::vector<float> (levels[0].begin(), levels[0].begin() + 8)));
    CHECK (test::constantLevel (2, 4, 0.0) == test::Channels (2, std::vector<float> (4, 1.0f)));
}

TEST_CASE ("A delay keeps the length, and stereo halves the right channel")
{
    const test::Channels audio { { 1.0f, 2.0f, 3.0f, 4.0f } };
    CHECK (test::delayed (audio, 0) == audio);
    CHECK (test::delayed (audio, 2) == test::Channels { { 0.0f, 0.0f, 1.0f, 2.0f } });
    CHECK (test::delayed (audio, 9) == test::Channels { { 0.0f, 0.0f, 0.0f, 0.0f } });
    CHECK (test::stereo ({ 1.0f, -2.0f }) == test::Channels { { 1.0f, -2.0f }, { 0.5f, -1.0f } });
}

TEST_CASE ("Noise bursts are loud, then quiet by the depth asked for, offset into their period")
{
    constexpr double sampleRate = 48000.0;
    const test::Bursts shape { .periodSeconds = 0.1, .loudSeconds = 0.04, .quietDb = -30.0 };
    const auto audio = test::bursts (1, 9600, sampleRate, 5, 0.0, shape);
    const auto white = test::noise (1, 9600, 5);
    for (std::size_t i = 0; i < audio[0].size(); ++i)
    {
        const bool loud = std::fmod (static_cast<double> (i) / sampleRate, 0.1) < 0.04;
        REQUIRE (audio[0][i] == static_cast<float> (2.0 * white[0][i] * (loud ? 1.0 : test::gainOf (-30.0))));
    }

    // Half a period in, the first sample is quiet.
    const auto offset = test::bursts (1, 1, sampleRate, 5, 0.05, shape);
    CHECK (offset[0][0] == static_cast<float> (2.0 * white[0][0] * test::gainOf (-30.0)));
}
