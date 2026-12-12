// The filters that can be moved every sample (OnePole.h, Svf.h): each shape's response is its analogue prototype's at
// the prewarped frequency (the trapezoidal rule's warp, tan (pi f / fs)), within a millionth of a decibel's worth;
// swept every sample over its whole range with a full-scale input, each stays finite and bounded; the DC blocker
// removes a DC offset and passes audio above its corner; nothing allocates; the SVF's default coefficients pass the
// input unchanged and reset clears the state, and the DC blocker's reset and prepare start it afresh, at the corner
// prepare was given.

#include "plugkit/OnePole.h"
#include "plugkit/Svf.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <random>
#include <vector>

using namespace plugkit;

namespace
{
using Complex = std::complex<double>;

constexpr std::array<double, 4> sampleRates { 44100.0, 48000.0, 96000.0, 192000.0 };

// A filter's impulse response, in double, run until the filter's state has decayed to a 1e-15 of the response's peak
// (or 2^22 samples). step takes the input sample and returns the output; stateSize the size of what is left in it.
template <typename Step, typename StateSize>
std::vector<double> impulseResponse (Step step, StateSize stateSize)
{
    std::vector<double> response;
    double peak = 0.0;
    for (int n = 0; n < (1 << 22); ++n)
    {
        const double y = step (n == 0 ? 1.0 : 0.0);
        response.push_back (y);
        peak = std::max (peak, std::abs (y));
        if (n > 16 && stateSize() < 1.0e-15 * peak)
            break;
    }
    return response;
}

// The response's value at frequency (Hz), by direct DFT in double, the phasor stepped by multiplication and renewed
// every 1024 samples so it keeps its length.
Complex responseAt (const std::vector<double>& response, double frequency, double sampleRate)
{
    const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
    const Complex rotate = std::polar (1.0, -w);
    Complex phasor = 1.0;
    Complex sum = 0.0;
    for (std::size_t n = 0; n < response.size(); ++n)
    {
        if (n % 1024 == 0)
            phasor = std::polar (1.0, -w * static_cast<double> (n));
        sum += response[n] * phasor;
        phasor *= rotate;
    }
    return sum;
}

// p = s / wc at frequency, warped as the trapezoidal rule warps it: j tan (pi f / fs) / tan (pi fc / fs).
Complex warpedP (double frequency, double corner, double sampleRate)
{
    return { 0.0, std::tan (std::numbers::pi * frequency / sampleRate) / std::tan (std::numbers::pi * corner / sampleRate) };
}

// The textbook analogue prototypes, written out apart from Svf.h's mixes.
Complex prototype (SvfShape shape, Complex p, double q, double gainDb)
{
    const double k = 1.0 / q;
    const double A = std::pow (10.0, gainDb / 40.0);
    const double rootA = std::sqrt (A);
    const Complex D = p * p + k * p + 1.0;
    switch (shape)
    {
        case SvfShape::lowPass: return 1.0 / D;
        case SvfShape::bandPass: return k * p / D;
        case SvfShape::highPass: return p * p / D;
        case SvfShape::notch: return (p * p + 1.0) / D;
        case SvfShape::peak: return (1.0 - p * p) / D;
        case SvfShape::allPass: return (p * p - k * p + 1.0) / D;
        case SvfShape::bell: return (p * p + k * A * p + 1.0) / (p * p + (k / A) * p + 1.0);
        case SvfShape::lowShelf: return A * (p * p + k * rootA * p + A) / (A * p * p + k * rootA * p + 1.0);
        case SvfShape::highShelf: return A * (A * p * p + k * rootA * p + 1.0) / (p * p + k * rootA * p + A);
    }
    return 0.0;
}

// The frequencies a response is read at: around the corner, well below and above it, and near Nyquist.
std::vector<double> readFrequencies (double corner, double sampleRate)
{
    std::vector<double> frequencies { 20.0 };
    for (const double ratio : { 0.25, 0.7, 1.0, 1.4, 4.0 })
        if (corner * ratio < 0.45 * sampleRate)
            frequencies.push_back (corner * ratio);
    frequencies.push_back (0.45 * sampleRate);
    return frequencies;
}

// How far a response may be from its prototype: a millionth of a decibel's worth of the larger of the two, from the
// double rounding of the steps and the DFT.
bool matches (Complex measured, Complex expected)
{
    return std::abs (measured - expected) <= 1.2e-7 * std::max (1.0, std::abs (expected));
}

constexpr std::array<SvfShape, 9> svfShapes { SvfShape::lowPass, SvfShape::bandPass, SvfShape::highPass,
                                               SvfShape::notch, SvfShape::peak, SvfShape::allPass,
                                               SvfShape::bell, SvfShape::lowShelf, SvfShape::highShelf };

bool readsGain (SvfShape shape)
{
    return shape == SvfShape::bell || shape == SvfShape::lowShelf || shape == SvfShape::highShelf;
}
} // namespace

TEST_CASE ("One-pole: low-pass, high-pass and allpass match their prototypes at the prewarped frequency")
{
    int checked = 0;
    for (const double sampleRate : sampleRates)
        for (const double corner : { 30.0, 1000.0, 12000.0, 0.45 * sampleRate })
        {
            const auto coefficients = onePole (corner, sampleRate);
            for (int output = 0; output < 3; ++output)
            {
                OnePoleState state;
                const auto response = impulseResponse (
                    [&] (double x)
                    {
                        const auto o = state.step (coefficients, x);
                        return output == 0 ? o.lowPass : (output == 1 ? o.highPass : o.allPass);
                    },
                    [&] { return std::abs (state.s); });

                for (const double frequency : readFrequencies (corner, sampleRate))
                {
                    const Complex p = warpedP (frequency, corner, sampleRate);
                    const Complex expected = output == 0 ? 1.0 / (1.0 + p) : (output == 1 ? p / (1.0 + p) : (1.0 - p) / (1.0 + p));
                    INFO ("fs " << sampleRate << ", corner " << corner << ", output " << output << ", at " << frequency);
                    CHECK (matches (responseAt (response, frequency, sampleRate), expected));
                    ++checked;
                }
            }
        }
    CHECK (checked > 200);
}

TEST_CASE ("One-pole: the corner is where it was asked for")
{
    for (const double sampleRate : sampleRates)
        for (const double corner : { 30.0, 1000.0, 12000.0 })
        {
            const auto coefficients = onePole (corner, sampleRate);
            OnePoleState lowState, allState;
            const auto low = impulseResponse ([&] (double x) { return lowState.lowPass (coefficients, x); },
                                              [&] { return std::abs (lowState.s); });
            const auto all = impulseResponse ([&] (double x) { return allState.allPass (coefficients, x); },
                                              [&] { return std::abs (allState.s); });
            INFO ("fs " << sampleRate << ", corner " << corner);
            CHECK (std::abs (20.0 * std::log10 (std::abs (responseAt (low, corner, sampleRate))) + 10.0 * std::log10 (2.0)) < 1.0e-6);
            CHECK (std::abs (std::arg (responseAt (all, corner, sampleRate)) + std::numbers::pi / 2.0) < 1.0e-6);
            CHECK (std::abs (std::abs (responseAt (all, 0.3 * corner, sampleRate)) - 1.0) < 1.0e-9);
        }
}

TEST_CASE ("One-pole: a corner past the highest sits at it, and 0 holds the filter")
{
    CHECK (prewarpedGain (30000.0, 48000.0) == prewarpedGain (0.4999 * 48000.0, 48000.0));
    CHECK (std::isfinite (prewarpedGain (24000.0, 48000.0)));
    CHECK (prewarpedGain (-5.0, 48000.0) == 0.0);

    OnePoleState state;
    state.s = 0.25;
    const auto held = state.step (onePole (0.0, 48000.0), 1.0);
    CHECK (held.lowPass == 0.25);
    CHECK (state.s == 0.25);
}

TEST_CASE ("SVF: every shape matches its prototype at the prewarped frequency")
{
    int checked = 0;
    for (const double sampleRate : sampleRates)
        for (const double corner : { 30.0, 1000.0, 12000.0, 0.45 * sampleRate })
            for (const double q : { 0.5, 1.0 / std::numbers::sqrt2, 4.0 })
                for (const SvfShape shape : svfShapes)
                    for (const double gainDb : { -18.0, 6.0, 24.0 })
                    {
                        if (! readsGain (shape) && gainDb != 6.0)
                            continue;

                        const auto coefficients = svf (shape, corner, q, gainDb, sampleRate);
                        SvfState state;
                        const auto response = impulseResponse ([&] (double x) { return state.process (coefficients, x); },
                                                               [&] { return std::abs (state.ic1) + std::abs (state.ic2); });

                        for (const double frequency : readFrequencies (corner, sampleRate))
                        {
                            const Complex expected = prototype (shape, warpedP (frequency, corner, sampleRate), q, gainDb);
                            INFO ("fs " << sampleRate << ", corner " << corner << ", Q " << q << ", shape "
                                        << static_cast<int> (shape) << ", " << gainDb << " dB, at " << frequency);
                            CHECK (matches (responseAt (response, frequency, sampleRate), expected));
                            ++checked;
                        }
                    }
    CHECK (checked > 3000);
}

TEST_CASE ("SVF: step's outputs are process's shapes")
{
    // step() gives all six outputs of the core; each is the one process() gives for its shape's coefficients.
    const double sampleRate = 48000.0;
    const auto input = test::noise (1, 4096, 7)[0];
    for (const double q : { 0.3, 2.0 })
    {
        const auto core = svf (SvfShape::lowPass, 2500.0, q, 0.0, sampleRate);
        for (const SvfShape shape : { SvfShape::lowPass, SvfShape::bandPass, SvfShape::highPass, SvfShape::notch,
                                      SvfShape::peak, SvfShape::allPass })
        {
            const auto coefficients = svf (shape, 2500.0, q, 0.0, sampleRate);
            SvfState stepped, processed;
            double worst = 0.0;
            for (const float sample : input)
            {
                const auto outputs = stepped.step (core, sample);
                const double fromStep = shape == SvfShape::lowPass    ? outputs.lowPass
                                        : shape == SvfShape::bandPass ? outputs.bandPass
                                        : shape == SvfShape::highPass ? outputs.highPass
                                        : shape == SvfShape::notch    ? outputs.notch
                                        : shape == SvfShape::peak     ? outputs.peak
                                                                      : outputs.allPass;
                worst = std::max (worst, std::abs (fromStep - processed.process (coefficients, static_cast<double> (sample))));
            }
            INFO ("shape " << static_cast<int> (shape) << ", Q " << q);
            CHECK (worst < 1.0e-12);
        }
    }
}

TEST_CASE ("SVF: a frequency and Q past their ends sit at them")
{
    const auto atEnd = svf (SvfShape::lowPass, 0.4999 * 48000.0, lowestSvfQ, 0.0, 48000.0);
    const auto past = svf (SvfShape::lowPass, 60000.0, 0.0, 0.0, 48000.0);
    CHECK (past.a1 == atEnd.a1);
    CHECK (past.a2 == atEnd.a2);
    CHECK (past.a3 == atEnd.a3);
    CHECK (past.k == atEnd.k);
}

namespace
{
// A full-scale input that moves: square waves of changing period at the full scale, then noise at it.
std::vector<double> fullScale (int numSamples, std::uint32_t seed)
{
    std::mt19937 random (seed);
    std::vector<double> input (static_cast<std::size_t> (numSamples));
    int period = 2;
    for (int n = 0; n < numSamples; ++n)
    {
        if (n % 4096 == 0)
            period = 2 + static_cast<int> (test::uniformDraw (random, 0.0, 400.0));
        input[static_cast<std::size_t> (n)] = n < numSamples / 2 ? ((n / std::max (1, period / 2)) % 2 == 0 ? 1.0 : -1.0)
                                                                 : test::uniformDraw (random, -1.0, 1.0);
    }
    return input;
}

// A log-spaced sweep's frequency at sample n: from 20 Hz to the highest corner and back every period samples, the
// highest corner reached at every sample rate (the count of steps follows from the period, not the range).
double sweptFrequency (int n, int period, double sampleRate)
{
    const double phase = static_cast<double> (n % period) / static_cast<double> (period);
    const double triangle = phase < 0.5 ? 2.0 * phase : 2.0 - 2.0 * phase;
    return 20.0 * std::pow (highestCornerRatio * sampleRate / 20.0, triangle);
}
} // namespace

TEST_CASE ("One-pole: swept every sample with a full-scale input, it stays finite and bounded")
{
    for (const double sampleRate : sampleRates)
    {
        const int numSamples = static_cast<int> (sampleRate);
        const auto input = fullScale (numSamples, 11);
        std::mt19937 random (3);
        for (const int period : { 2, 64, 4800 })
        {
            OnePoleState state;
            double worst = 0.0;
            double worstState = 0.0;
            bool finite = true;
            bool reachedTop = false;
            for (int n = 0; n < numSamples; ++n)
            {
                // A period of 2 jumps from 20 Hz to the top and back every other sample; the rest also jump at random.
                const double frequency = n % 7 == 0 ? 20.0 * std::pow (highestCornerRatio * sampleRate / 20.0, test::unitDraw (random))
                                                    : sweptFrequency (n, period, sampleRate);
                reachedTop = reachedTop || frequency >= highestCornerRatio * sampleRate * (1.0 - 1.0e-12);
                const auto o = state.step (onePole (frequency, sampleRate), input[static_cast<std::size_t> (n)]);
                finite = finite && std::isfinite (o.lowPass) && std::isfinite (o.highPass) && std::isfinite (o.allPass);
                worst = std::max ({ worst, std::abs (o.lowPass), std::abs (o.highPass), std::abs (o.allPass) });
                worstState = std::max (worstState, std::abs (state.s));
            }
            INFO ("fs " << sampleRate << ", period " << period);
            CHECK (reachedTop);
            CHECK (finite);
            // A step takes the state to (1 - 2G) s + 2G x, with G = g / (1 + g) under 1, so with |x| <= 1 the state
            // can never pass the highest corner's g = tan (pi 0.4999): a Nyquist-rate input at a corner near Nyquist
            // is what drives it up. The low-pass is G x + (1 - G) s, the high-pass x less that, the allpass twice it
            // less x.
            const double stateBound = prewarpedGain (highestCornerRatio * sampleRate, sampleRate);
            CHECK (worstState <= stateBound);
            CHECK (worst <= 3.0 * (1.0 + stateBound));
        }
    }
}

TEST_CASE ("SVF: swept every sample with a full-scale input, every shape stays finite and bounded")
{
    // Frequency, Q and gain all move every sample. What must stay bounded is the integrators' state: it holds no more
    // than a resonance of Q 20 rings to (under 100 here), and doesn't grow however long the sweep runs. An output is a
    // mix of the input and the state, so it is bounded by the mix's coefficients times that (a Q of 0.025 is a k of
    // 40, and +30 dB of shelf is 31.6 times).
    constexpr double stateBound = 400.0;
    for (const double sampleRate : sampleRates)
    {
        const int numSamples = static_cast<int> (sampleRate);
        const auto input = fullScale (numSamples, 5);
        for (const SvfShape shape : svfShapes)
            for (const int period : { 2, 64, 4800 })
            {
                std::mt19937 random (9);
                SvfState state;
                double worstOver = 0.0; // how far an output went past its mix's bound, as a fraction of it
                double worstStateFirstHalf = 0.0, worstStateSecondHalf = 0.0;
                bool finite = true;
                bool reachedTop = false;
                for (int n = 0; n < numSamples; ++n)
                {
                    const double frequency = n % 7 == 0 ? 20.0 * std::pow (highestCornerRatio * sampleRate / 20.0, test::unitDraw (random))
                                                        : sweptFrequency (n, period, sampleRate);
                    reachedTop = reachedTop || frequency >= highestCornerRatio * sampleRate * (1.0 - 1.0e-12);
                    // Q from the lowest to 20 and gain from -30 to +30 dB, both moved every sample.
                    const double q = lowestSvfQ * std::pow (20.0 / lowestSvfQ, test::unitDraw (random));
                    const double gainDb = test::uniformDraw (random, -30.0, 30.0);
                    const auto coefficients = svf (shape, frequency, q, gainDb, sampleRate);
                    const double y = state.process (coefficients, input[static_cast<std::size_t> (n)]);
                    const double stateSize = std::max (std::abs (state.ic1), std::abs (state.ic2));
                    finite = finite && std::isfinite (y) && std::isfinite (state.ic1) && std::isfinite (state.ic2);
                    (n < numSamples / 2 ? worstStateFirstHalf : worstStateSecondHalf) =
                        std::max (n < numSamples / 2 ? worstStateFirstHalf : worstStateSecondHalf, stateSize);
                    const double mixBound = std::abs (coefficients.m0) + (std::abs (coefficients.m1) + std::abs (coefficients.m2)) * stateBound;
                    worstOver = std::max (worstOver, std::abs (y) / mixBound);
                }
                INFO ("fs " << sampleRate << ", shape " << static_cast<int> (shape) << ", period " << period);
                CHECK (reachedTop);
                CHECK (finite);
                CHECK (worstStateFirstHalf < stateBound);
                CHECK (worstStateSecondHalf < stateBound);
                CHECK (worstOver <= 1.0);
            }
    }
}

TEST_CASE ("SVF: a long sweep's state doesn't grow")
{
    // Ten seconds at 96 kHz, a resonance of Q 20 jumped between 20 Hz and the top every other sample: the state's
    // largest in each second stays within twice the first second's.
    const double sampleRate = 96000.0;
    std::mt19937 random (21);
    SvfState state;
    std::vector<double> worstPerSecond;
    for (int second = 0; second < 10; ++second)
    {
        double worst = 0.0;
        for (int n = 0; n < static_cast<int> (sampleRate); ++n)
        {
            const double frequency = n % 2 == 0 ? 20.0 : highestCornerRatio * sampleRate;
            state.process (svf (SvfShape::lowPass, frequency, 20.0, 0.0, sampleRate), test::uniformDraw (random, -1.0, 1.0));
            worst = std::max ({ worst, std::abs (state.ic1), std::abs (state.ic2) });
        }
        worstPerSecond.push_back (worst);
    }
    for (const double worst : worstPerSecond)
    {
        CHECK (std::isfinite (worst));
        CHECK (worst < 2.0 * worstPerSecond.front());
    }
}

TEST_CASE ("DC blocker: removes a DC offset and passes audio above its corner")
{
    for (const double sampleRate : sampleRates)
    {
        DcBlocker blocker;
        blocker.prepare (2, sampleRate);
        CHECK (blocker.getNumChannels() == 2);

        // A step of DC on one channel, full-scale, falls under -120 dB (a millionth) within 0.25 s; the other channel's
        // silence stays silent.
        const int quarterSecond = static_cast<int> (std::ceil (0.25 * sampleRate));
        float last = 1.0f;
        for (int n = 0; n < quarterSecond; ++n)
        {
            last = blocker.process (0, 1.0f);
            CHECK (blocker.process (1, 0.0f) == 0.0f);
        }
        INFO ("fs " << sampleRate);
        CHECK (std::abs (last) < 1.0e-6f);

        // Its response, from an impulse: 40 Hz within 0.3 dB, 1 kHz within 0.001 dB, nothing at DC.
        blocker.reset();
        std::vector<double> response;
        for (int n = 0; n < static_cast<int> (sampleRate); ++n)
            response.push_back (static_cast<double> (blocker.process (0, n == 0 ? 1.0f : 0.0f)));
        const auto db = [&] (double frequency) { return 20.0 * std::log10 (std::abs (responseAt (response, frequency, sampleRate))); };
        CHECK (db (40.0) > -0.3);
        CHECK (db (1000.0) > -0.001);
        CHECK (db (1000.0) < 0.001);
        CHECK (db (1.0) < -20.0);
    }
}

TEST_CASE ("DC blocker: a block in place is the sample-at-a-time result")
{
    DcBlocker byBlock, bySample;
    byBlock.prepare (2, 48000.0, 20.0);
    bySample.prepare (2, 48000.0, 20.0);
    auto audio = test::noise (2, 1000, 4);
    for (auto& channel : audio)
        for (auto& sample : channel)
            sample += 0.3f;
    auto expected = audio;
    for (int channel = 0; channel < 2; ++channel)
        for (auto& sample : expected[static_cast<std::size_t> (channel)])
            sample = bySample.process (channel, sample);
    float* channels[] { audio[0].data(), audio[1].data() };
    byBlock.process (channels, 1000);
    CHECK (audio == expected);
}

TEST_CASE ("SVF: the default coefficients pass the input unchanged, and reset clears the state")
{
    // The default coefficients (SvfCoefficients {}) are documented as passing the input unchanged: a1 of 1, a2 and a3
    // of 0, the mix's m0 of 1. Both overloads give the input back, and leave the state clear.
    SvfState state;
    CHECK (state.isClear());
    auto input = test::noise (1, 256, 11)[0];
    for (const float x : input)
    {
        CHECK (state.process (SvfCoefficients {}, x) == x);
        CHECK (state.process (SvfCoefficients {}, static_cast<double> (x)) == static_cast<double> (x));
    }
    CHECK (state.isClear());

    // isClear() reads both integrators' states: either one nonzero means not clear.
    SvfState partial;
    partial.ic1 = 0.0;
    partial.ic2 = 0.5;
    CHECK_FALSE (partial.isClear());
    partial.ic1 = 0.5;
    partial.ic2 = 0.0;
    CHECK_FALSE (partial.isClear());

    // A reset clears the state: after some samples through a low-pass the state is not clear, reset() empties it, and
    // the same 256 samples through the same coefficients give what a fresh state gives.
    const auto coefficients = svf (SvfShape::lowPass, 1000.0, 0.7, 0.0, 48000.0);
    SvfState driven;
    for (std::size_t n = 0; n < 64; ++n)
        driven.process (coefficients, static_cast<double> (input[n]));
    REQUIRE_FALSE (driven.isClear());
    driven.reset();
    CHECK (driven.isClear());

    SvfState fresh;
    for (const float x : input)
        CHECK (driven.process (coefficients, static_cast<double> (x)) == fresh.process (coefficients, static_cast<double> (x)));
}

TEST_CASE ("DC blocker: reset and prepare start it afresh, at the corner prepare was given")
{
    // prepare() resets the state it sets up, and reset() clears it: both start the blocker afresh, prepare at the
    // corner it was given.
    DcBlocker blocker;
    blocker.prepare (1, 48000.0);
    float last = 0.0f;
    for (int n = 0; n < 100; ++n)
        last = blocker.process (0, 1.0f);
    REQUIRE (last < 0.95f);
    blocker.prepare (1, 48000.0, 100.0);

    auto input = test::noise (1, 256, 12)[0];
    DcBlocker fresh;
    fresh.prepare (1, 48000.0, 100.0);
    for (const float x : input)
        CHECK (blocker.process (0, x) == fresh.process (0, x));

    // A reset after some audio gives the same comparison again.
    for (int n = 0; n < 100; ++n)
        blocker.process (0, 1.0f);
    blocker.reset();

    DcBlocker anotherFresh;
    anotherFresh.prepare (1, 48000.0, 100.0);
    for (const float x : input)
        CHECK (blocker.process (0, x) == anotherFresh.process (0, x));

    // After a reset, the response is the one its corner gives: -3.0103 dB (-10 log10 2) at 100 Hz, near unity at 1000.
    blocker.reset();
    std::vector<double> response;
    for (int n = 0; n < 48000; ++n)
        response.push_back (static_cast<double> (blocker.process (0, n == 0 ? 1.0f : 0.0f)));
    const auto db = [&] (double frequency) { return 20.0 * std::log10 (std::abs (responseAt (response, frequency, 48000.0))); };
    INFO ("100 Hz");
    CHECK (std::abs (db (100.0) + 3.0103) < 0.01);
    INFO ("1000 Hz");
    CHECK (db (1000.0) > -0.05);
}

TEST_CASE ("Sweepable filters: nothing allocates")
{
    DcBlocker blocker;
    blocker.prepare (2, 48000.0);
    std::vector<float> left (512, 0.5f), right (512, -0.5f);
    float* channels[] { left.data(), right.data() };

    test::AllocationGuard guard;
    OnePoleState onePoleState;
    SvfState svfState;
    double sum = 0.0;
    for (int n = 0; n < 512; ++n)
    {
        const double frequency = 100.0 + 30.0 * n;
        sum += onePoleState.step (onePole (frequency, 48000.0), 0.5).allPass;
        sum += svfState.process (svf (SvfShape::highShelf, frequency, 0.7, 6.0, 48000.0), 0.5);
        sum += svfState.step (svf (SvfShape::lowPass, frequency, 0.7, 0.0, 48000.0), 0.5).notch;
    }
    blocker.process (channels, 512);
    CHECK (guard.allocations() == 0);
    CHECK (std::isfinite (sum));
}
