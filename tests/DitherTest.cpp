// Dither (plugkit/Dither.h), new in plugkit for limiter1: Off passes the audio through bit for bit; at 16 and
// 24 bit the output sits on the word length's grid and its noise is TPDF's plus rounding's, a half step RMS, flat with
// Flat; Light and Strong lower the noise from 2 to 5 kHz under Flat's; the noise follows 1 - H(z) as designed; a seed
// repeats a render; nothing allocates.

#include "plugkit/Dither.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"
#include "plugkit/test/Spectrum.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using namespace plugkit;
using Depth = Dither::Depth;
using Shaping = Dither::Shaping;

namespace
{

constexpr int frame = 4096;
constexpr int frames = 64;

// The added noise (output less input) of a quiet sine through dither, in double so nothing else rounds it.
std::vector<double> addedNoise (Depth depth, Shaping shaping, double sampleRate, std::uint32_t seed = 1)
{
    Dither dither;
    dither.prepare (sampleRate, 1, seed);
    dither.set (depth, shaping);
    std::vector<double> input (frame * frames), output;
    for (std::size_t n = 0; n < input.size(); ++n)
        input[n] = 0.01 * std::sin (2.0 * std::numbers::pi * 997.0 * static_cast<double> (n) / sampleRate);
    output = input;
    double* channels[] { output.data() };
    dither.process (channels, 1, static_cast<int> (output.size()));
    for (std::size_t n = 0; n < output.size(); ++n)
        output[n] -= input[n];
    return output;
}

double rmsDb (const std::vector<double>& noise)
{
    double sum = 0.0;
    for (const double s : noise)
        sum += s * s;
    return 10.0 * std::log10 (sum / static_cast<double> (noise.size()));
}

// The noise's average power in [low, high) Hz, in dB, over Hann-windowed frames.
double bandDb (const std::vector<double>& noise, double sampleRate, double low, double high)
{
    double total = 0.0;
    int bins = 0;
    for (int f = 0; f < frames; ++f)
    {
        std::vector<double> windowed (frame);
        for (int n = 0; n < frame; ++n)
            windowed[static_cast<std::size_t> (n)] = noise[static_cast<std::size_t> (f * frame + n)] * (0.5 - 0.5 * std::cos (2.0 * std::numbers::pi * n / frame));
        const auto spectrum = test::fft (windowed);
        for (int k = 1; k < frame / 2; ++k)
        {
            const double hz = k * sampleRate / frame;
            if (hz >= low && hz < high)
            {
                total += std::norm (spectrum[static_cast<std::size_t> (k)]);
                ++bins;
            }
        }
    }
    return 10.0 * std::log10 (total / bins);
}

} // namespace

TEST_CASE ("Dither Off passes every sample through bit for bit")
{
    Dither dither;
    dither.prepare (48000.0, 2);
    dither.set (Depth::off, GENERATE (Shaping::flat, Shaping::light, Shaping::strong));
    const auto input = test::noise (2, 4096, 3);
    auto output = input;
    float* channels[] { output[0].data(), output[1].data() };
    dither.process (channels, 2, 4096);
    CHECK (output == input);
}

TEST_CASE ("Dithered output sits on the word length's grid")
{
    const auto depth = GENERATE (Depth::bits16, Depth::bits24);
    const auto shaping = GENERATE (Shaping::flat, Shaping::strong);
    Dither dither;
    dither.prepare (44100.0, 1);
    dither.set (depth, shaping);
    auto audio = test::noise (1, 8192, 6).front();
    float* channels[] { audio.data() };
    dither.process (channels, 1, 8192);
    const double step = Dither::stepOf (depth);
    for (const float s : audio)
    {
        const double steps = static_cast<double> (s) / step;
        REQUIRE (steps == std::round (steps));
    }
}

TEST_CASE ("Flat dither adds a flat noise floor of half a step RMS")
{
    const auto depth = GENERATE (Depth::bits16, Depth::bits24);
    const double sampleRate = GENERATE (44100.0, 96000.0);
    CAPTURE (sampleRate);
    const auto noise = addedNoise (depth, Shaping::flat, sampleRate);
    const double expected = 20.0 * std::log10 (Dither::stepOf (depth) / 2.0); // -96.3 dBFS at 16 bit
    CHECK (std::abs (rmsDb (noise) - expected) < 0.2);
    // Flat: each quarter of the band within 1 dB of the whole.
    const double whole = bandDb (noise, sampleRate, 20.0, sampleRate / 2.0);
    for (int q = 0; q < 4; ++q)
        CHECK (std::abs (bandDb (noise, sampleRate, q * sampleRate / 8.0 + 20.0, (q + 1) * sampleRate / 8.0) - whole) < 1.0);
}

TEST_CASE ("Light and Strong lower the noise from 2 to 5 kHz under Flat's")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);
    const auto band = [&] (Shaping s) { return bandDb (addedNoise (Depth::bits16, s, sampleRate), sampleRate, 2000.0, 5000.0); };
    const double flat = band (Shaping::flat), light = band (Shaping::light), strong = band (Shaping::strong);
    CHECK (light < flat - 3.0);
    CHECK (strong < light - 3.0);
}

TEST_CASE ("Shaped noise follows its design, 1 - H(z) on Flat's floor")
{
    const double sampleRate = 48000.0;
    const auto shaping = GENERATE (Shaping::light, Shaping::strong);
    Dither dither;
    dither.prepare (sampleRate, 1);
    dither.set (Depth::bits16, shaping);
    const auto taps = dither.shapingTaps();
    const auto noise = addedNoise (Depth::bits16, shaping, sampleRate);
    const auto flat = addedNoise (Depth::bits16, Shaping::flat, sampleRate);
    for (const double hz : { 1000.0, 3500.0, 8000.0, 16000.0 })
    {
        CAPTURE (hz);
        const std::complex<double> z = std::polar (1.0, -2.0 * std::numbers::pi * hz / sampleRate);
        const double designDb = 20.0 * std::log10 (std::abs (1.0 - taps[0] * z - taps[1] * z * z));
        const double low = hz * 0.95, high = hz * 1.05;
        const double measured = bandDb (noise, sampleRate, low, high) - bandDb (flat, sampleRate, low, high);
        // In the notch the design is far down; the measurement only needs to be well down too.
        if (designDb < -12.0)
            CHECK (measured < -10.0);
        else
            CHECK (std::abs (measured - designDb) < 1.5);
    }
}

TEST_CASE ("A seed repeats a dithered render, and another seed makes another")
{
    CHECK (addedNoise (Depth::bits16, Shaping::light, 48000.0, 7) == addedNoise (Depth::bits16, Shaping::light, 48000.0, 7));
    CHECK (addedNoise (Depth::bits16, Shaping::light, 48000.0, 7) != addedNoise (Depth::bits16, Shaping::light, 48000.0, 8));
}

TEST_CASE ("Dither allocates nothing as it plays and its settings change")
{
    Dither dither;
    dither.prepare (48000.0, 2);
    auto audio = test::noise (2, 512, 2);
    float* channels[] { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    for (int block = 0; block < 300; ++block)
    {
        dither.set (static_cast<Depth> (block / 50 % 3), static_cast<Shaping> (block / 30 % 3));
        dither.process (channels, 2, 512);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Dither's shaping taps: exact at 48 kHz, redesigned by prepare, the notch held to 0.45 of the rate")
{
    Dither d;
    d.prepare (48000.0, 1);
    d.set (Depth::bits16, Shaping::light);
    auto taps = d.shapingTaps();
    CHECK (std::abs (taps[0] - 1.2556218381457636) <= 1.0e-12);
    CHECK (std::abs (taps[1] - -0.49) <= 1.0e-12);
    d.set (Depth::bits16, Shaping::strong);
    taps = d.shapingTaps();
    CHECK (std::abs (taps[0] - 1.704058208912108) <= 1.0e-12);
    CHECK (std::abs (taps[1] - -0.9025) <= 1.0e-12);
    d.set (Depth::bits16, Shaping::flat);
    taps = d.shapingTaps();
    CHECK (taps[0] == 0.0);
    CHECK (taps[1] == 0.0);
    d.set (Depth::bits16, Shaping::strong);
    d.prepare (6000.0, 1);
    taps = d.shapingTaps();
    CHECK (std::abs (taps[0] - -1.8070073809607918) <= 1.0e-12);
    CHECK (std::abs (taps[1] - -0.9025) <= 1.0e-12);
}

TEST_CASE ("Dither holds full scale under 1 - step, and reset starts a render again")
{
    Dither d;
    d.prepare (48000.0, 1);
    d.set (Depth::bits16, Shaping::flat);
    const int count = 4096;
    const double step = Dither::stepOf (Depth::bits16);
    std::vector<float> audio (count, 1.0f);
    float* channels[] { audio.data() };
    d.process (channels, 1, count);
    for (const float s : audio)
        CHECK (s == static_cast<float> (1.0 - step));
    std::vector<float> down (count, -1.0f);
    channels[0] = down.data();
    d.process (channels, 1, count);
    bool sawFull = false;
    for (const float s : down)
    {
        CHECK (s >= -1.0f);
        CHECK (s <= -1.0f + step);
        sawFull = sawFull || (s == -1.0f);
    }
    CHECK (sawFull);

    auto noiseA = test::noise (1, 4096, 9).front();
    Dither a;
    a.prepare (48000.0, 1, 5);
    a.set (Depth::bits16, Shaping::strong);
    float* chA[] { noiseA.data() };
    a.process (chA, 1, 4096);
    a.reset();
    auto noiseB = test::noise (1, 4096, 9).front();
    float* chB[] { noiseB.data() };
    a.process (chB, 1, 4096);

    auto noiseC = test::noise (1, 4096, 9).front();
    Dither b;
    b.prepare (48000.0, 1, 5);
    b.set (Depth::bits16, Shaping::strong);
    float* chC[] { noiseC.data() };
    b.process (chC, 1, 4096);

    CHECK (noiseB == noiseC);
}
