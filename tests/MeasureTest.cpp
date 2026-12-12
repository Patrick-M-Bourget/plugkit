// New in plugkit: the tests of test_support's measurements (plugkit/test/Measure.h), against blocks whose answers are
// known in closed form: a one-pole low-pass, a gain, and tones with and without a click.

#include "plugkit/test/Measure.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace plugkit;

namespace
{

// y[n] = (1 - a) x[n] + a y[n-1]: unity at DC, its response to a step 1 - a^(n+1), and to frequency w
// (1 - a) / (1 - a e^-jw).
struct OnePole
{
    double a;
    double y = 0.0;

    void operator() (float* samples, int count)
    {
        for (int i = 0; i < count; ++i)
            samples[i] = static_cast<float> (y = (1.0 - a) * samples[i] + a * y);
    }

    std::complex<double> response (double frequency, double sampleRate) const
    {
        return (1.0 - a) / (1.0 - a * std::polar (1.0, -2.0 * std::numbers::pi * frequency / sampleRate));
    }
};

} // namespace

TEST_CASE ("Every block cut runs every sample once, in order, in blocks of the sizes given")
{
    const auto& cut = GENERATE (from_range (test::blockCuts()));
    test::Channels audio (2, std::vector<float> (5000));
    std::vector<int> sizes;
    float next = 0.0f;
    test::processInBlocks (
        [&] (float* const* channels, int numChannels, int numSamples) {
            REQUIRE (numChannels == 2);
            sizes.push_back (numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                channels[0][i] = next;
                channels[1][i] = -next;
                next += 1.0f;
            }
        },
        audio,
        cut);
    for (std::size_t i = 0; i < audio[0].size(); ++i)
    {
        REQUIRE (audio[0][i] == static_cast<float> (i));
        REQUIRE (audio[1][i] == -static_cast<float> (i));
    }
    for (std::size_t b = 0; b + 1 < sizes.size(); ++b)
        REQUIRE (sizes[b] == cut[b % cut.size()]);
}

TEST_CASE ("An impulse response measures a block's magnitude and phase at any frequency")
{
    constexpr double sampleRate = 48000.0;
    const double a = GENERATE (0.5, 0.99, 0.9999);
    CAPTURE (a);
    OnePole pole { a };
    const auto response = test::impulseResponse (pole);

    // It ran until it decayed, in whole blocks.
    CHECK (response.size() % 4096 == 0);
    CHECK (std::abs (response.back()) < 1.0e-9 * (1.0 - a));

    const OnePole reference { a };
    for (const double f : test::frequenciesUpToNyquist (sampleRate, 32))
    {
        CAPTURE (f);
        const auto expected = reference.response (f, sampleRate);
        CHECK (std::abs (test::magnitudeDb (response, f, sampleRate) - 20.0 * std::log10 (std::abs (expected))) < 1.0e-4);
        CHECK (std::abs (test::phase (response, f, sampleRate) - std::arg (expected)) < 1.0e-4);
    }
    CHECK (std::abs (test::magnitudeDb (response, 0.0, sampleRate)) < 1.0e-4);
}

TEST_CASE ("Frequencies up to Nyquist run from 10 Hz to Nyquist, rising")
{
    const auto frequencies = test::frequenciesUpToNyquist (44100.0, 50);
    REQUIRE (frequencies.size() == 50);
    CHECK (std::abs (frequencies.front() - 10.0) < 1.0e-9);
    CHECK (std::abs (frequencies.back() - 22050.0) < 1.0e-9);
    for (std::size_t i = 1; i < frequencies.size(); ++i)
        REQUIRE (frequencies[i] > frequencies[i - 1]);
}

TEST_CASE ("A step response's crossings fall where a one-pole's time constant puts them")
{
    // A one-pole's step response is 1 - a^(n+1): it reaches a fraction f at the first n with a^(n+1) <= 1 - f.
    constexpr double a = 0.999;
    OnePole pole { a };
    const auto response = test::stepResponse (pole, 10000, 97);
    std::vector<double> moved (response.begin(), response.end());
    const auto c = test::crossings (moved, 0.0, 1.0);
    const auto expected = [] (double fraction) { return static_cast<int> (std::ceil (std::log (1.0 - fraction) / std::log (a))); };
    REQUIRE (c.sixtyThree.has_value());
    REQUIRE (c.ninety.has_value());
    CHECK (std::abs (*c.sixtyThree - expected (test::oneTimeConstant)) <= 1);
    CHECK (std::abs (*c.ninety - expected (test::ninetyPercent)) <= 1);
    CHECK (c.held == 0);

    // A move that waits 50 samples before it starts reads 50 held, and one that never gets there has no crossings.
    std::vector<double> late (50, 0.0);
    late.insert (late.end(), moved.begin(), moved.end());
    const auto waited = test::crossings (late, 0.0, 1.0);
    CHECK (waited.held == 50);
    CHECK (*waited.sixtyThree == *c.sixtyThree + 50);
    const auto never = test::crossings (std::vector<double> (100, 0.2), 0.0, 1.0);
    CHECK (! never.sixtyThree);
    CHECK (! never.ninety);
}

TEST_CASE ("The true peak finds a tone's peak between samples, which the sample peak misses")
{
    // A quarter of the sample rate, 45 degrees off the samples: every sample is at 0.707 of the tone's peak.
    constexpr double sampleRate = 48000.0;
    const test::Channels tone { test::sine (12000.0, 0.0, sampleRate, 4800, std::numbers::pi / 4.0) };
    CHECK (std::abs (test::samplePeak (tone) - std::sqrt (0.5)) < 1.0e-6);
    CHECK (std::abs (20.0 * std::log10 (test::truePeak (tone, 200))) < 0.01);

    // On samples, the true peak is never under the sample peak, and a tone at a low frequency has little in between.
    const test::Channels low { test::sine (100.0, -6.0, sampleRate, 4800, 0.3), test::sine (200.0, -3.0, sampleRate, 4800) };
    CHECK (test::truePeak (low) >= test::samplePeak (low));
    CHECK (std::abs (20.0 * std::log10 (test::truePeak (low)) - -3.0) < 0.01);
}

TEST_CASE ("A gain reads in dB, sample by sample")
{
    const std::vector<float> input { 1.0f, 0.5f, -0.25f };
    const std::vector<float> output { 0.5f, 0.5f, -0.5f };
    const auto gain = test::gainDb (input, output);
    CHECK (std::abs (gain[0] - 20.0 * std::log10 (0.5)) < 1.0e-12);
    CHECK (gain[1] == 0.0);
    CHECK (std::abs (gain[2] - 20.0 * std::log10 (2.0)) < 1.0e-12);
}

TEST_CASE ("A click in a tone reads over the click limit, and a clean tone under it")
{
    constexpr double frequency = 440.0;
    const auto rate = GENERATE (44100.0, 48000.0, 96000.0);
    test::Channels clean { test::sine (frequency, -6.0, rate, 9600), test::sine (frequency, -12.0, rate, 9600, 1.0) };
    CHECK (test::discontinuity (clean, frequency, rate) < 1.01);
    CHECK (test::discontinuity (clean, frequency, rate) < test::clickLimit);

    // The tone's level jumps by 3 dB part-way through: a step in the waveform.
    auto clicked = clean;
    for (std::size_t i = 4800; i < clicked[1].size(); ++i)
        clicked[1][i] *= static_cast<float> (test::gainOf (3.0));
    CHECK (test::discontinuity (clicked, frequency, rate) > test::clickLimit);
    // From the first sample whose corner is all after the jump, it's clean again.
    CHECK (test::discontinuity (clicked, frequency, rate, 4802) < test::clickLimit);
}

TEST_CASE ("The worst relative error is 0 for a match, scaled or not, and grows with a sample off")
{
    const test::Channels expected { { 1.0f, -0.5f, 0.25f }, { 0.0f, 2.0f, 4.0f } };
    CHECK (test::worstRelativeError (expected, expected) == 0.0);
    test::Channels halved = expected;
    for (auto& channel : halved)
        for (auto& x : channel)
            x *= 0.5f;
    CHECK (test::worstRelativeError (halved, expected, 0.5) == 0.0);

    auto off = expected;
    off[1][2] = 4.04f;
    CHECK (std::abs (test::worstRelativeError (off, expected) - 0.01) < 1.0e-6);
    off[1][0] = 1.0e-9f;
    CHECK (test::worstRelativeError (off, expected) == 1.0);
}
