// New in plugkit, with the Crossover (plugkit#87): Linkwitz-Riley 24 dB/oct splits whose bands sum back flat at every
// sample rate the suite supports, -6 dB each at a split, a crossover moved while playing without a click, and nothing
// allocated as they run.

#include "plugkit/Crossover.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::Crossover;

namespace
{

constexpr double sampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

// The impulse response of each band, and of their sum, over length samples.
struct Responses
{
    std::vector<std::vector<double>> bands;
    std::vector<double> sum;
};

Responses impulseResponses (Crossover& crossover, int length)
{
    Responses r;
    r.bands.assign (static_cast<std::size_t> (crossover.bands()), std::vector<double> (static_cast<std::size_t> (length)));
    r.sum.assign (static_cast<std::size_t> (length), 0.0);
    for (int n = 0; n < length; ++n)
    {
        crossover.step();
        const auto bands = crossover.process (0, n == 0 ? 1.0 : 0.0);
        for (int b = 0; b < crossover.bands(); ++b)
        {
            r.bands[static_cast<std::size_t> (b)][static_cast<std::size_t> (n)] = bands[static_cast<std::size_t> (b)];
            r.sum[static_cast<std::size_t> (n)] += bands[static_cast<std::size_t> (b)];
        }
    }
    return r;
}

// The magnitude, in dB, of an impulse response at hz.
double magnitudeDb (const std::vector<double>& response, double hz, double sampleRate)
{
    std::complex<double> sum {};
    const double w = 2.0 * std::numbers::pi * hz / sampleRate;
    for (std::size_t n = 0; n < response.size(); ++n)
        sum += response[n] * std::polar (1.0, -w * static_cast<double> (n));
    return 20.0 * std::log10 (std::abs (sum));
}

// 20 Hz to 20 kHz, in third octaves.
std::vector<double> thirdOctaves()
{
    std::vector<double> f;
    for (double hz = 20.0; hz <= 20000.0 * 1.0001; hz *= std::pow (2.0, 1.0 / 3.0))
        f.push_back (std::min (hz, 20000.0));
    return f;
}

} // namespace

TEST_CASE ("A Crossover's bands sum back flat, within 0.01 dB from 20 Hz to 20 kHz, with two, three and four bands at every sample rate")
{
    struct Layout
    {
        int bands;
        std::vector<double> at;
    };
    const Layout layouts[] = { { 2, { 1000.0 } }, { 3, { 200.0, 3000.0 } }, { 4, { 120.0, 1000.0, 8000.0 } }, { 3, { 5000.0, 300.0 } } };
    for (const double rate : sampleRates)
        for (const auto& layout : layouts)
        {
            Crossover crossover;
            crossover.prepare (rate, layout.bands);
            for (std::size_t i = 0; i < layout.at.size(); ++i)
                crossover.setFrequencyNow (static_cast<int> (i), layout.at[i]);
            const auto r = impulseResponses (crossover, 1 << 15);
            double worst = 0.0;
            for (const double hz : thirdOctaves())
                worst = std::max (worst, std::abs (magnitudeDb (r.sum, hz, rate)));
            INFO (layout.bands << " bands at " << rate << " Hz");
            CHECK (worst < 0.01);
        }
}

TEST_CASE ("At a split each side is 6 dB down, and two octaves past it the other side's band has fallen by 24 dB an octave")
{
    for (const double rate : sampleRates)
    {
        Crossover crossover;
        crossover.prepare (rate, 2);
        crossover.setFrequencyNow (0, 1000.0);
        const auto r = impulseResponses (crossover, 1 << 14);
        INFO (rate);
        CHECK_THAT (magnitudeDb (r.bands[0], 1000.0, rate), WithinAbs (-6.02, 0.02));
        CHECK_THAT (magnitudeDb (r.bands[1], 1000.0, rate), WithinAbs (-6.02, 0.02));
        // Two octaves away: about 48 dB down (a little more above, where the bilinear form warps towards Nyquist).
        CHECK (magnitudeDb (r.bands[0], 4000.0, rate) < -45.0);
        CHECK (magnitudeDb (r.bands[1], 250.0, rate) < -45.0);
        // And in the band's own range, flat.
        CHECK_THAT (magnitudeDb (r.bands[0], 100.0, rate), WithinAbs (0.0, 0.01));
        CHECK_THAT (magnitudeDb (r.bands[1], 10000.0, rate), WithinAbs (0.0, 0.05));
    }
}

TEST_CASE ("A crossover moved while playing glides there without a click, and the bands still sum to the input's level")
{
    const double rate = 48000.0;
    Crossover crossover;
    crossover.prepare (rate, 3);
    crossover.setFrequencyNow (0, 200.0);
    crossover.setFrequencyNow (1, 3000.0);
    // A 700 Hz sine, in the middle band, until the low crossover jumps past it to 2 kHz.
    const double hz = 700.0, amplitude = 0.5;
    const int length = static_cast<int> (rate * 0.4), moveAt = static_cast<int> (rate * 0.2);
    std::vector<double> low, sum;
    for (int n = 0; n < length; ++n)
    {
        if (n == moveAt)
            crossover.setFrequency (0, 2000.0);
        crossover.step();
        const auto bands = crossover.process (0, amplitude * std::sin (2.0 * std::numbers::pi * hz * n / rate));
        low.push_back (bands[0]);
        sum.push_back (bands[0] + bands[1] + bands[2]);
    }
    // The glide arrives within about 50 ms.
    CHECK_THAT (crossover.frequency (0), WithinAbs (2000.0, 0.01));

    // No click: the low band's second difference while it moves stays within a few times a full-scale 700 Hz sine's.
    const double sineCurve = amplitude * std::pow (2.0 * std::numbers::pi * hz / rate, 2.0);
    double worstCurve = 0.0;
    for (int n = moveAt - 10; n < length - 1; ++n)
        worstCurve = std::max (worstCurve, std::abs (low[static_cast<std::size_t> (n + 1)] - 2.0 * low[static_cast<std::size_t> (n)]
                                                     + low[static_cast<std::size_t> (n - 1)]));
    CHECK (worstCurve < 2.0 * sineCurve);
    // The low band took the sine over: at the end it carries nearly all of it.
    double lowPeak = 0.0, sumPeak = 0.0;
    for (int n = length - 4800; n < length; ++n)
    {
        lowPeak = std::max (lowPeak, std::abs (low[static_cast<std::size_t> (n)]));
        sumPeak = std::max (sumPeak, std::abs (sum[static_cast<std::size_t> (n)]));
    }
    CHECK (lowPeak > 0.8 * amplitude);
    // The sum keeps the sine's level throughout, the move included (an allpass, near enough while it glides).
    for (int n = 4800; n < length; ++n)
        CHECK (std::abs (sum[static_cast<std::size_t> (n)]) < amplitude * 1.02);
    CHECK_THAT (sumPeak, WithinAbs (amplitude, 0.005));
}

TEST_CASE ("A Crossover's two channels split independently, and it allocates nothing as it runs")
{
    Crossover crossover;
    crossover.prepare (48000.0, 4);
    plugkit::test::AllocationGuard guard;
    double energy = 0.0;
    for (int n = 0; n < 4800; ++n)
    {
        if (n == 1000)
            crossover.setFrequency (1, 2500.0);
        crossover.step();
        const auto left = crossover.process (0, n == 0 ? 1.0 : 0.0);
        const auto right = crossover.process (1, 0.0);
        for (int b = 0; b < 4; ++b)
        {
            energy += left[static_cast<std::size_t> (b)] * left[static_cast<std::size_t> (b)];
            CHECK (right[static_cast<std::size_t> (b)] == 0.0);
        }
    }
    CHECK (guard.allocations() == 0);
    CHECK (energy > 0.0);
}

TEST_CASE ("A Crossover keeps its crossovers inside the range it can split at")
{
    Crossover crossover;
    crossover.prepare (44100.0, 2);
    crossover.setFrequencyNow (0, 1.0);
    CHECK_THAT (crossover.frequency (0), WithinAbs (Crossover::lowestFrequency, 1.0e-9));
    crossover.setFrequencyNow (0, 40000.0);
    CHECK_THAT (crossover.frequency (0), WithinAbs (Crossover::highestShare * 44100.0, 1.0e-9));
    // Bands past the count are silent.
    crossover.step();
    const auto bands = crossover.process (0, 1.0);
    CHECK (bands[2] == 0.0);
    CHECK (bands[3] == 0.0);
}

TEST_CASE ("A Crossover holds its band count, split numbers and channel numbers to their ranges")
{
    Crossover crossover;
    crossover.prepare (48000.0, 1);
    CHECK (crossover.bands() == 2);
    CHECK (crossover.splitCount() == 1);
    crossover.prepare (48000.0, 9);
    CHECK (crossover.bands() == 4);
    CHECK (crossover.splitCount() == 3);

    Crossover fresh;
    fresh.prepare (48000.0, 4);
    CHECK (fresh.frequency (0) == 100.0);
    CHECK (fresh.frequency (1) == 800.0);
    CHECK (fresh.frequency (2) == 6400.0);

    fresh.setFrequencyNow (-1, 500.0);
    CHECK (fresh.frequency (0) == 500.0);
    fresh.setFrequencyNow (7, 5000.0);
    CHECK (fresh.frequency (2) == 5000.0);
    CHECK (fresh.frequency (1) == 800.0);
    CHECK (fresh.frequency (-3) == 500.0);
    CHECK (fresh.frequency (9) == 5000.0);

    Crossover a, b;
    a.prepare (48000.0, 3);
    b.prepare (48000.0, 3);
    for (int n = 0; n < 256; ++n)
    {
        const double impulse = n == 0 ? 1.0 : 0.0;
        a.step();
        b.step();
        const auto bandsA = a.process (5, impulse);
        const auto zero = a.process (-1, 0.0);
        for (std::size_t i = 0; i < zero.size(); ++i)
            CHECK (zero[i] == 0.0);
        const auto bandsB = b.process (1, impulse);
        for (std::size_t i = 0; i < bandsA.size(); ++i)
            CHECK (bandsA[i] == bandsB[i]);
        CHECK (bandsA[3] == 0.0);
    }
}

TEST_CASE ("A Crossover keeps a crossover set before prepare, lands a glide at once on prepare, and reset forgets what it heard")
{
    auto signal = [](int n) { return 0.7 * std::sin (0.05 * n) + 0.2 * ((n % 7) - 3) / 3.0; };

    Crossover crossover;
    crossover.setFrequency (0, 30000.0);
    crossover.prepare (96000.0, 2);
    CHECK (crossover.frequency (0) == 30000.0);
    crossover.prepare (44100.0, 2);
    CHECK (crossover.frequency (0) == Crossover::highestShare * 44100.0);
    crossover.prepare (96000.0, 2);
    CHECK (crossover.frequency (0) == 30000.0);

    crossover.prepare (48000.0, 2);
    crossover.setFrequencyNow (0, 1000.0);
    crossover.setFrequency (0, 4000.0);
    CHECK (crossover.frequency (0) == 1000.0);
    crossover.step();
    CHECK (crossover.frequency (0) > 1000.0);
    CHECK (crossover.frequency (0) < 4000.0);
    for (int n = 0; n < 100; ++n)
        crossover.step();
    CHECK (crossover.frequency (0) < 4000.0);
    crossover.prepare (48000.0, 2);
    CHECK (crossover.frequency (0) == 4000.0);

    crossover.prepare (48000.0, 2);
    crossover.setFrequency (1, 2000.0);
    for (int n = 0; n < 4800; ++n)
        crossover.step();
    CHECK (crossover.frequency (1) == 800.0);
    crossover.prepare (48000.0, 3);
    CHECK (crossover.frequency (1) == 2000.0);

    Crossover a, b;
    a.prepare (48000.0, 4);
    b.prepare (48000.0, 4);
    a.setFrequencyNow (0, 120.0);
    a.setFrequencyNow (1, 1000.0);
    a.setFrequencyNow (2, 8000.0);
    b.setFrequencyNow (0, 120.0);
    b.setFrequencyNow (1, 1000.0);
    b.setFrequencyNow (2, 8000.0);
    for (int n = 0; n < 2000; ++n)
    {
        a.step();
        const auto x = signal (n);
        a.process (0, x);
        a.process (1, x);
    }
    a.reset();
    for (int n = 0; n < 512; ++n)
    {
        const double impulse = n == 0 ? 1.0 : 0.0;
        a.step();
        b.step();
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto bandsA = a.process (channel, impulse);
            const auto bandsB = b.process (channel, impulse);
            for (std::size_t i = 0; i < bandsA.size(); ++i)
                CHECK (bandsA[i] == bandsB[i]);
        }
    }
    for (int n = 0; n < 2000; ++n)
    {
        a.step();
        const auto x = signal (n);
        a.process (0, x);
        a.process (1, x);
    }
    a.prepare (48000.0, 4);

    Crossover c;
    c.prepare (48000.0, 4);
    c.setFrequencyNow (0, 120.0);
    c.setFrequencyNow (1, 1000.0);
    c.setFrequencyNow (2, 8000.0);
    for (int n = 0; n < 512; ++n)
    {
        const double impulse = n == 0 ? 1.0 : 0.0;
        a.step();
        c.step();
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto bandsA = a.process (channel, impulse);
            const auto bandsC = c.process (channel, impulse);
            for (std::size_t i = 0; i < bandsA.size(); ++i)
                CHECK (bandsA[i] == bandsC[i]);
        }
    }
}

// Frozen regression for plugkit#683. Identical twins, except one receives a rejected command.
// Count mismatches without invoking Catch or allocating on the guarded audio path.
namespace
{
struct Crossover683Result
{
    int stateErrors = 0, sampleErrors = 0, controlErrors = 0;
    std::size_t allocations = 0;
};

bool same683 (double a, double b)
{
    return std::isfinite (a) && std::isfinite (b)
        && std::bit_cast<std::uint64_t> (a) == std::bit_cast<std::uint64_t> (b);
}

void compare683 (const Crossover& a, const Crossover& b, Crossover683Result& result)
{
    result.stateErrors += a.bands() != b.bands() || a.splitCount() != b.splitCount();
    for (int s = 0; s < Crossover::maxSplits; ++s)
        result.stateErrors += ! same683 (a.frequency (s), b.frequency (s));
}

void render683 (Crossover& a, Crossover& b, int channels, int samples, Crossover683Result& result)
{
    compare683 (a, b, result);
    for (int n = 0; n < samples; ++n)
    {
        a.step();
        b.step();
        compare683 (a, b, result);
        for (int channel = 0; channel < channels; ++channel)
        {
            const double x = 0.6 * std::sin (0.041 * n + 0.37 * channel)
                           + 0.15 * std::cos (0.37 * n + 1.1 * channel);
            const auto av = a.process (channel, x), bv = b.process (channel, x);
            for (int band = 0; band < Crossover::maxBands; ++band)
                result.sampleErrors += ! same683 (av[static_cast<std::size_t> (band)], bv[static_cast<std::size_t> (band)]);
        }
    }
}

using FrequencySetter683 = void (Crossover::*) (int, double);

// stage 0: steady; 1: active glide; 2: before first prepare (default or set destination);
// 3: dormant split becomes active. Every rejection must be a complete no-op.
Crossover683Result rejection683 (int stage, int bandCount, int channels, int split,
                                 FrequencySetter683 setter, bool explicitTarget = true)
{
    Crossover a, b;
    Crossover683Result result;
    {
        plugkit::test::AllocationGuard guard;
        const double nan = std::numeric_limits<double>::quiet_NaN();
        constexpr double rate = 48000.0;
        if (stage == 2)
        {
            if (explicitTarget)
            {
                (a.*setter) (split, 30000.0);
                (b.*setter) (split, 30000.0);
            }
            (a.*setter) (split, nan);
            a.prepare (rate, bandCount);
            b.prepare (rate, bandCount);
        }
        else if (stage == 3)
        {
            a.prepare (rate, 2);
            b.prepare (rate, 2);
            a.setFrequency (split, 30000.0);
            b.setFrequency (split, 30000.0);
            (a.*setter) (split, nan);
            render683 (a, b, channels, 257, result);
            a.prepare (96000.0, bandCount);
            b.prepare (96000.0, bandCount);
        }
        else
        {
            a.prepare (rate, bandCount);
            b.prepare (rate, bandCount);
            a.setFrequencyNow (split, 850.0);
            b.setFrequencyNow (split, 850.0);
            render683 (a, b, channels, 257, result);
            if (stage == 1)
            {
                a.setFrequency (split, 3600.0);
                b.setFrequency (split, 3600.0);
                render683 (a, b, channels, 113, result);
                result.controlErrors += ! (b.frequency (split) > 850.0 && b.frequency (split) < 3600.0);
            }
            (a.*setter) (split, nan);
        }
        render683 (a, b, channels, 257, result);
        (a.*setter) (split, nan); // repeated bad command while audio is live
        render683 (a, b, channels, 9600, result);
        if (stage == 1)
            result.controlErrors += ! same683 (b.frequency (split), 3600.0);

        // Reprepare before a valid replacement: exposes a corrupted destination even if live output seemed fine.
        a.prepare (96000.0, bandCount);
        b.prepare (96000.0, bandCount);
        render683 (a, b, channels, 257, result);
        (a.*setter) (split, 1900.0);
        (b.*setter) (split, 1900.0);
        render683 (a, b, channels, 24000, result);
        result.controlErrors += ! same683 (b.frequency (split), 1900.0);
        result.allocations = guard.allocations();
    }
    return result;
}

// Infinity is not NaN: retain existing lower/upper clamps for both setters.
Crossover683Result clamp683 (FrequencySetter683 setter, bool positive)
{
    Crossover a, b;
    Crossover683Result result;
    {
        plugkit::test::AllocationGuard guard;
        constexpr double rate = 44100.0;
        const double edge = positive ? Crossover::highestShare * rate : Crossover::lowestFrequency;
        const double inf = std::numeric_limits<double>::infinity();
        a.prepare (rate, 4);
        b.prepare (rate, 4);
        render683 (a, b, 2, 257, result);
        (a.*setter) (1, positive ? inf : -inf);
        (b.*setter) (1, edge);
        render683 (a, b, 2, 9600, result);
        result.controlErrors += ! same683 (b.frequency (1), edge);
        // Valid finite requests still work after a clamped infinity.
        (a.*setter) (1, 2200.0);
        (b.*setter) (1, 2200.0);
        render683 (a, b, 2, 9600, result);
        result.controlErrors += ! same683 (b.frequency (1), 2200.0);
        result.allocations = guard.allocations();
    }
    return result;
}

} // namespace

TEST_CASE ("Crossover rejects NaN without changing a valid destination or glide", "[crossover683]")
{
    for (const auto setter : { &Crossover::setFrequency, &Crossover::setFrequencyNow })
        for (int bands = 2; bands <= 4; ++bands)
            for (int channels = 1; channels <= 2; ++channels)
                for (int split = 0; split < bands - 1; ++split)
                    for (int stage = 0; stage < 4; ++stage)
                    {
                        if (stage == 3 && split == 0) continue;
                        for (const bool explicitTarget : { false, true })
                        {
                            if (stage != 2 && ! explicitTarget) continue;
                            CAPTURE (bands, channels, split, stage, explicitTarget,
                                     setter == &Crossover::setFrequencyNow);
                            const auto result = rejection683 (stage, bands, channels, split, setter, explicitTarget);
                            CHECK (result.controlErrors == 0);
                            CHECK (result.allocations == 0);
                            CHECK (result.stateErrors == 0);
                            CHECK (result.sampleErrors == 0);
                        }
                    }
}

TEST_CASE ("Crossover keeps infinity and finite frequency clamps", "[crossover683]")
{
    for (const auto setter : { &Crossover::setFrequency, &Crossover::setFrequencyNow })
        for (const bool positive : { false, true })
        {
            CAPTURE (positive, setter == &Crossover::setFrequencyNow);
            const auto result = clamp683 (setter, positive);
            CHECK (result.controlErrors == 0);
            CHECK (result.allocations == 0);
            CHECK (result.stateErrors == 0);
            CHECK (result.sampleErrors == 0);
        }
}
