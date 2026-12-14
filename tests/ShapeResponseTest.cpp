// Rewritten from eq1's tests/engine/ShapeResponseTest.cpp (eq1 at dbb1127), which drives eq1's Engine and its
// bandResponseDb, against designBand directly: the same grids and tolerances. Listed in eq1#231.

#include "Measure.h"

#include "plugkit/ShapeDesign.h"
#include "plugkit/Units.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using namespace plugkit;

namespace
{

// The analog targets (eq1's ADR 0001). Shelves are Butterworth shelves of order Slope / 6 whose
// Frequency is where they reach half their Gain in dB. Q sets the corner resonance: each
// second-order section's Q is the Butterworth one scaled by (Q / 0.71)^(1 / sections), so
// Q 0.71 is a plain Butterworth shelf and the resonance stays alike at any Slope.
double lowShelfDb (double f, double frequency, double gain, int order, double q)
{
    const double g = std::pow (10.0, gain / 20.0);
    const double rz = std::pow (g, 1.0 / (2.0 * order)), rp = 1.0 / rz;
    const int pairs = order / 2;
    const double resonance = pairs > 0 ? std::pow (q / std::sqrt (0.5), 1.0 / pairs) : 1.0;
    const std::complex<double> s { 0.0, f / frequency };

    std::complex<double> h = 1.0;
    for (int k = 1; k <= pairs; ++k)
    {
        const double sectionQ = resonance / (2.0 * std::sin ((2 * k - 1) * std::numbers::pi / (2.0 * order)));
        h *= (s * s + s * rz / sectionQ + rz * rz) / (s * s + s * rp / sectionQ + rp * rp);
    }
    if (order % 2 == 1)
        h *= (s + rz) / (s + rp);
    return 20.0 * std::log10 (std::abs (h));
}

double highShelfDb (double f, double frequency, double gain, int order, double q)
{
    return gain + lowShelfDb (f, frequency, -gain, order, q);
}

double tiltShelfDb (double f, double frequency, double gain, int order, double q)
{
    return highShelfDb (f, frequency, gain, order, q) - gain / 2.0;
}

// Flat Tilt: a straight line through 0 dB at Frequency; Gain is the tilt across 20 Hz to 20 kHz.
double flatTiltDb (double f, double frequency, double gain)
{
    return gain / std::log2 (20000.0 / 20.0) * std::log2 (f / frequency);
}

// Low Cut and High Cut: Butterworth of the given order with Frequency at -3 dB, each second-order
// section's Q scaled by (Q / 0.71)^(1 / sections) as for shelves. Order 32 is Brickwall.
double cutDb (double f, double frequency, int order, double q, bool lowCut)
{
    const int pairs = order / 2;
    const double resonance = pairs > 0 ? std::pow (q / std::sqrt (0.5), 1.0 / pairs) : 1.0;
    const std::complex<double> s = lowCut ? std::complex<double> { 0.0, -frequency / f } : std::complex<double> { 0.0, f / frequency };

    std::complex<double> h = 1.0;
    for (int k = 1; k <= pairs; ++k)
    {
        const double sectionQ = resonance / (2.0 * std::sin ((2 * k - 1) * std::numbers::pi / (2.0 * order)));
        h /= s * s + s / sectionQ + 1.0;
    }
    if (order % 2 == 1)
        h /= s + 1.0;
    return 20.0 * std::log10 (std::abs (h));
}

// Allowed Cut error in dB, above and below the target, by where Frequency sits relative to Nyquist
// (eq1's docs/dsp/filter-design.md, "Test tolerances"). A steep Cut's dB error at its corner says little,
// so the target may shift by a twelfth of an octave either way.
struct CutTolerance
{
    double above, below;
};

CutTolerance cutTolerance (Shape s, double sampleRate, double frequency, double q)
{
    const double position = frequency / (sampleRate / 2.0);
    const int region = position <= 0.45 ? 0 : position <= 0.73 ? 1 : 2;
    constexpr CutTolerance lowCut[] = { { 1.5, 3.0 }, { 2.0, 3.0 }, { 4.0, 3.0 } };
    constexpr CutTolerance resonantLowCut[] = { { 4.5, 1.0 }, { 6.0, 1.0 }, { 6.0, 9.0 } };
    constexpr CutTolerance highCut[] = { { 0.5, 1.0 }, { 1.0, 5.0 }, { 1.0, 12.0 } };
    if (s == Shape::HighCut)
        return highCut[region];
    return q > 2.0 ? resonantLowCut[region] : lowCut[region];
}

// Butterworth low-pass of the given order (plain, Q 0.71), evaluated at the complex s given.
std::complex<double> butterworth (std::complex<double> s, int order)
{
    std::complex<double> h = 1.0;
    for (int k = 1; k <= order / 2; ++k)
        h /= s * s + s * 2.0 * std::sin ((2 * k - 1) * std::numbers::pi / (2.0 * order)) + 1.0;
    if (order % 2 == 1)
        h /= s + 1.0;
    return h;
}

// Band Pass: the Butterworth low-pass of order Slope / 6 at s -> Q (s + 1/s).
double bandPassDb (double f, double frequency, int order, double q)
{
    const double x = f / frequency;
    return 20.0 * std::log10 (std::abs (butterworth ({ 0.0, q * (x - 1.0 / x) }, order)));
}

// Notch: the Butterworth low-pass of order Slope / 12 at s -> 1 / (Q (s + 1/s)), silent at Frequency.
double notchDb (double f, double frequency, int order, double q)
{
    const double x = f / frequency;
    if (std::abs (x - 1.0) < 1.0e-12)
        return -400.0;
    return 20.0 * std::log10 (std::abs (butterworth (1.0 / std::complex<double> { 0.0, q * (x - 1.0 / x) }, order)));
}

// All Pass: Butterworth poles of order Slope / 6, Q scaled as for Cuts, with mirrored zeros. Its
// phase in radians, unwrapped: -pi/2 x order at Frequency.
double allPassPhase (double f, double frequency, int order, double q)
{
    const double x = f / frequency;
    const int pairs = order / 2;
    const double resonance = pairs > 0 ? std::pow (q / std::sqrt (0.5), 1.0 / pairs) : 1.0;
    double phase = order % 2 == 1 ? -2.0 * std::atan (x) : 0.0;
    for (int k = 1; k <= pairs; ++k)
    {
        const double sectionQ = resonance / (2.0 * std::sin ((2 * k - 1) * std::numbers::pi / (2.0 * order)));
        phase -= 2.0 * std::atan2 (x / sectionQ, 1.0 - x * x);
    }
    return phase;
}

// Allowed Band Pass and Notch error in dB, read as for Cuts (eq1's docs/dsp/filter-design.md, "Test tolerances").
CutTolerance bandTolerance (Shape s, double sampleRate, double frequency, int order)
{
    const double position = frequency / (sampleRate / 2.0);
    const int region = position <= 0.45 ? 0 : position <= 0.73 ? 1 : 2;
    constexpr CutTolerance bandPass[] = { { 0.5, 1.0 }, { 2.0, 2.5 }, { 5.0, 2.0 } };
    constexpr CutTolerance steepBandPass[] = { { 2.5, 5.5 }, { 3.0, 6.0 }, { 5.0, 9.0 } };
    constexpr CutTolerance notch[] = { { 0.1, 6.0 }, { 0.1, 6.5 }, { 0.1, 6.5 } };
    if (s == Shape::Notch)
        return notch[region];
    return order > 4 ? steepBandPass[region] : bandPass[region];
}

// Allowed All Pass phase error in degrees below Frequency.
double allPassToleranceDegrees (double sampleRate, double frequency, int order)
{
    const double position = frequency / (sampleRate / 2.0);
    return position <= 0.45 ? 6.0 * order + 6.0 : position <= 0.73 ? 20.0 * order + 10.0 : 50.0 * order + 10.0;
}

BandShape shape (Shape s, double frequency, double gain, double q, double slope)
{
    return { .shape = s, .slope = slope, .gain = gain, .frequency = frequency, .q = q };
}

// Allowed shelf error as a share of the curve's own span in dB (eq1's docs/dsp/filter-design.md, "Test
// tolerances"): resonant shelves (Q above 2) split each section in two biquads, and come within 12% up
// to 0.45 x Nyquist as gentle ones do. Nearer Nyquist shelves are the limits of a cascade of
// decramped biquads (eq1's ADR 0001): resonant ones a little more up to 0.73 x Nyquist, and as gentle ones
// do above it.
double shelfToleranceDb (double sampleRate, double frequency, double q, double spanDb)
{
    const double position = frequency / (sampleRate / 2.0);
    const bool resonant = q > 2.0;
    const double share = position <= 0.45 ? 0.12 : position <= 0.73 ? (resonant ? 0.15 : 0.12) : 0.45;
    return 0.6 * (position > 0.73 ? 1.0 : 0.1) + share * spanDb;
}

std::vector<float> responseOf (double sampleRate, const BandShape& band)
{
    return test::impulseResponse (designBand (band, sampleRate));
}

// The band's magnitude response in dB at frequency, or at each of frequencies, worked out from its design: eq1's
// bandResponseDb (eq1's engine/src/Response.cpp), on a BandShape.
double bandResponseDb (const BandShape& band, double frequency, double sampleRate)
{
    return gainToDecibels (std::abs (responseAt (designBand (band, sampleRate), frequency, sampleRate)));
}

void bandResponseDb (const BandShape& band, const double* frequencies, double* db, int count, double sampleRate)
{
    const auto cascade = designBand (band, sampleRate);
    for (int i = 0; i < count; ++i)
        db[i] = gainToDecibels (std::abs (responseAt (cascade, frequencies[i], sampleRate)));
}

// The highest Frequency eq1's Band takes (eq1's parameterRanges::frequency, engine/include/eq1/Settings.h).
constexpr double highestFrequency = 30000.0;

} // namespace

TEST_CASE ("Low Shelf, High Shelf and Tilt Shelf match their analog targets up to Nyquist across Slopes", "[response]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE (20.0, 200.0, 2000.0, 9000.0, 15000.0, 20000.0);
    const double gain = GENERATE (-30.0, -6.0, 3.0, 18.0);
    const int order = GENERATE (1, 2, 5, 16);
    const double q = GENERATE (0.1, std::sqrt (0.5), 2.0, 10.0, 40.0);
    const Shape s = GENERATE (Shape::LowShelf, Shape::HighShelf, Shape::TiltShelf);
    if (frequency > 0.91 * sampleRate / 2.0)
        return;

    const auto target = [&] (double f) {
        switch (s)
        {
            case Shape::LowShelf: return lowShelfDb (f, frequency, gain, order, q);
            case Shape::HighShelf: return highShelfDb (f, frequency, gain, order, q);
            default: return tiltShelfDb (f, frequency, gain, order, q);
        }
    };

    const auto response = responseOf (sampleRate, shape (s, frequency, gain, q, 6.0 * order));
    const auto frequencies = test::frequenciesUpToNyquist (sampleRate, 64);

    double span = 0.0;
    for (double f : frequencies)
        span = std::max (span, std::abs (target (f) - target (frequencies.front())));
    span = std::max (span, std::abs (gain));

    for (double f : frequencies)
    {
        CAPTURE (sampleRate, frequency, gain, order, q, static_cast<int> (s), f);
        const double error = test::magnitudeDb (response, f, sampleRate) - target (f);
        REQUIRE (std::abs (error) <= shelfToleranceDb (sampleRate, frequency, q, span));
    }
}

// The test above reads shelves at a few Frequencies; a resonant shelf's error can peak sharply
// between them, where a section's zeros or poles sit near Nyquist. This one moves Frequency in small
// steps through that region, and reads the response at 201 points, as the filter lab does
// (eq1's docs/dsp/filter-design.md, "Test tolerances").
TEST_CASE ("Resonant shelves match their analog targets wherever a section's zeros or poles near Nyquist", "[response]")
{
    // The second-order section's zeros and poles sit at rz and 1 / rz times Frequency (Low Shelf; a
    // High Shelf's are the reciprocals). The one at Frequency / rz sits below Frequency, which stays below
    // 0.91 x Nyquist, so never nears it. The one at rz x Frequency is placed in 41 steps from 0.9 to 1.1 x
    // Nyquist, or to as high as the highest Frequency puts it (30 kHz at 96 kHz), so every case asserts.
    // A sample rate, Gain and order where no Frequency in range puts it near Nyquist is left out.
    struct Case
    {
        double sampleRate, gain;
        int order;
        double rz, highest;
    };
    std::vector<Case> cases;
    for (double sampleRate : { 44100.0, 48000.0, 96000.0 })
        for (double gain : { -30.0, -12.0, 18.0 })
            for (int order : { 2, 3 })
            {
                const double nyquist = sampleRate / 2.0;
                const double rz = std::pow (10.0, std::abs (gain) / 20.0 / (2.0 * order));
                const double highest = std::min (1.1, rz * std::min (highestFrequency, 0.91 * nyquist) / nyquist);
                if (highest >= 0.9)
                    cases.push_back ({ sampleRate, gain, order, rz, highest });
            }
    const auto [sampleRate, gain, order, rz, highest] = GENERATE_REF (from_range (cases));
    const double q = 40.0;
    const Shape s = GENERATE (Shape::LowShelf, Shape::HighShelf, Shape::TiltShelf);
    const int step = GENERATE (range (0, 41));
    const double atNyquist = 0.9 + (highest - 0.9) * step / 40.0;
    const double frequency = atNyquist * sampleRate / 2.0 / rz;

    const auto target = [&] (double f) {
        switch (s)
        {
            case Shape::LowShelf: return lowShelfDb (f, frequency, gain, order, q);
            case Shape::HighShelf: return highShelfDb (f, frequency, gain, order, q);
            default: return tiltShelfDb (f, frequency, gain, order, q);
        }
    };

    const auto response = responseOf (sampleRate, shape (s, frequency, gain, q, 6.0 * order));
    const auto frequencies = test::frequenciesUpToNyquist (sampleRate, 201);

    double span = std::abs (gain);
    for (double f : frequencies)
        span = std::max (span, std::abs (target (f) - target (frequencies.front())));

    double worst = 0.0, at = 0.0;
    for (double f : frequencies)
    {
        const double error = std::abs (test::magnitudeDb (response, f, sampleRate) - target (f));
        if (error > worst)
            worst = error, at = f;
    }
    CAPTURE (sampleRate, frequency, atNyquist, gain, order, static_cast<int> (s), at, worst / span);
    REQUIRE (worst <= shelfToleranceDb (sampleRate, frequency, q, span));
}

TEST_CASE ("Butterworth shelves reach half their Gain at Frequency and their full Gain away from it")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    const double gain = GENERATE (-12.0, 9.0);
    const int order = GENERATE (1, 2, 4, 8);

    const auto low = responseOf (sampleRate, shape (Shape::LowShelf, 1000.0, gain, std::sqrt (0.5), 6.0 * order));
    const auto high = responseOf (sampleRate, shape (Shape::HighShelf, 1000.0, gain, std::sqrt (0.5), 6.0 * order));

    CAPTURE (sampleRate, gain, order);
    CHECK (std::abs (test::magnitudeDb (low, 1000.0, sampleRate) - gain / 2.0) < 0.05);
    CHECK (std::abs (test::magnitudeDb (high, 1000.0, sampleRate) - gain / 2.0) < 0.05);
    CHECK (std::abs (test::magnitudeDb (low, 0.0, sampleRate) - gain) < 0.01);
    CHECK (std::abs (test::magnitudeDb (high, 0.0, sampleRate)) < 0.01);
    CHECK (std::abs (test::magnitudeDb (high, 10000.0, sampleRate) - highShelfDb (10000.0, 1000.0, gain, order, std::sqrt (0.5))) < 0.05);
}

TEST_CASE ("Shelves with Q up to 2 are not split")
{
    // A second-order shelf section splits in two biquads only above Q 2 (eq1's docs/dsp/filter-design.md,
    // "Resonant shelves"); at Q 2 and below its second biquad is exactly the identity. These are the
    // responses of the one-biquad-per-section design, at 9 kHz and 48 kHz, where splitting would move them.
    struct Case
    {
        Shape shape;
        double gain, q, slope;
        std::array<double, 4> db; // at 1, 8, 18 and 23 kHz
    };
    const auto c = GENERATE (Case { Shape::LowShelf, 9.0, 2.0, 12.0, { 9.0994679337321944, 8.4852111455845485, -1.7745513217091082, -1.2806725360796831 } },
                             Case { Shape::HighShelf, -18.0, 2.0, 30.0, { 0.082341297325950066, -2.1773083835241107, -19.508722410628859, -19.123085188912516 } },
                             Case { Shape::TiltShelf, -18.0, 2.0, 96.0, { 9.0490250697074242, 9.341024692623094, -9.5165753055864819, -9.4831426936126277 } },
                             Case { Shape::TiltShelf, 9.0, 1.3, 96.0, { -4.5155470563740021, -4.4573842734796001, 4.6349089990587036, 4.6438701606414403 } },
                             Case { Shape::LowShelf, -18.0, std::sqrt (0.5), 30.0, { -17.996857067935061, -12.626592818257674, -0.13720529112251345, -0.0050163627390651232 } });
    const BandShape band = shape (c.shape, 9000.0, c.gain, c.q, c.slope);
    constexpr std::array<double, 4> at { 1000.0, 8000.0, 18000.0, 23000.0 };
    for (size_t i = 0; i < at.size(); ++i)
    {
        CAPTURE (static_cast<int> (c.shape), c.gain, c.q, c.slope, at[i]);
        CHECK (std::abs (bandResponseDb (band, at[i], 48000.0) - c.db[i]) < 1.0e-6);
    }
}

TEST_CASE ("Flat Tilt is a straight line in dB per octave through Frequency", "[response]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE (30.0, 1000.0, 12000.0);
    const double gain = GENERATE (-30.0, -4.0, 9.0, 30.0);

    const auto response = responseOf (sampleRate, shape (Shape::FlatTilt, frequency, gain, 1.0, 12.0));
    for (double f : test::frequenciesUpToNyquist (sampleRate, 64))
    {
        // The line holds from 20 Hz until the cascade ends at 40 kHz, or near Nyquist.
        if (f < 20.0 || f > std::min (30000.0, 0.9 * sampleRate / 2.0))
            continue;
        CAPTURE (sampleRate, frequency, gain, f);
        const double error = test::magnitudeDb (response, f, sampleRate) - flatTiltDb (f, frequency, gain);
        REQUIRE (std::abs (error) <= 0.05 + 0.03 * std::abs (gain));
    }
}

TEST_CASE ("Low Cut and High Cut match their analog targets up to Nyquist at every Slope and Brickwall", "[response]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE (20.0, 200.0, 2000.0, 9000.0, 15000.0, 20000.0);
    const int order = GENERATE (range (1, 17), 32);
    const double q = GENERATE (0.1, std::sqrt (0.5), 2.0, 10.0, 40.0);
    const Shape s = GENERATE (Shape::LowCut, Shape::HighCut);
    if (frequency > 0.91 * sampleRate / 2.0)
        return;

    // Cuts ignore Gain, so a stored Gain must not show.
    auto settings = shape (s, frequency, 9.0, q, order == 32 ? 96.0 : 6.0 * order);
    settings.brickwall = order == 32;
    const auto response = responseOf (sampleRate, settings);
    const auto tolerance = cutTolerance (s, sampleRate, frequency, q);
    const double twelfth = std::exp2 (1.0 / 12.0);

    for (double f : test::frequenciesUpToNyquist (sampleRate, 64))
    {
        const auto target = [&] (double at) { return cutDb (at, frequency, order, q, s == Shape::LowCut); };
        const double lowest = std::min ({ target (f / twelfth), target (f), target (f * twelfth) });
        const double highest = std::max ({ target (f / twelfth), target (f), target (f * twelfth) });
        const double measured = test::magnitudeDb (response, f, sampleRate);

        CAPTURE (sampleRate, frequency, order, q, static_cast<int> (s), f, target (f), measured);
        // Never louder than the curve; below -60 dB anything quieter will do.
        REQUIRE (measured <= std::max (highest, -60.0) + tolerance.above);
        // Never quieter than the curve while it is still within 24 dB of the passband.
        if (lowest > -24.0)
            REQUIRE (measured >= lowest - tolerance.below);
    }
}

TEST_CASE ("A Cut or Band Pass at a Slope of 0 passes the signal unchanged")
{
    const Shape s = GENERATE (Shape::LowCut, Shape::HighCut, Shape::BandPass);
    const double slope = GENERATE (0.0, 2.9);
    const auto response = responseOf (48000.0, shape (s, 1000.0, 12.0, 1.0, slope));

    CAPTURE (static_cast<int> (s), slope);
    for (size_t i = 0; i < response.size(); ++i)
        REQUIRE (response[i] == (i == 0 ? 1.0f : 0.0f));
}

TEST_CASE ("Brickwall has no effect on Shapes other than the Cuts")
{
    const Shape s = GENERATE (filter ([] (Shape shape) { return shape != Shape::LowCut && shape != Shape::HighCut; },
                                      from_range (test::allShapes)));
    auto brickwall = shape (s, 1000.0, 9.0, 1.0, 24.0);
    brickwall.brickwall = true;

    const auto with = responseOf (48000.0, brickwall);
    const auto without = responseOf (48000.0, shape (s, 1000.0, 9.0, 1.0, 24.0));

    CAPTURE (static_cast<int> (s));
    REQUIRE (with == without);
}

TEST_CASE ("Cuts, Notch, Band Pass and All Pass stay stable across their whole range, including Frequency above Nyquist")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    const double frequency = GENERATE (10.0, 1000.0, 20000.0, 22000.0, 30000.0);
    const double q = GENERATE (0.025, 0.71, 40.0);
    const int order = GENERATE (1, 2, 16, 32);
    const Shape s = GENERATE (Shape::LowCut, Shape::HighCut, Shape::Notch, Shape::BandPass, Shape::AllPass);

    auto settings = shape (s, frequency, 0.0, q, order == 32 ? 96.0 : 6.0 * order);
    settings.brickwall = order == 32;
    const auto response = responseOf (sampleRate, settings);

    CAPTURE (sampleRate, frequency, q, order, static_cast<int> (s));
    REQUIRE (std::all_of (response.begin(), response.end(), [] (float x) { return std::isfinite (x); }));
    const auto tail = response.end() - 4096;
    const auto magnitude = [] (float a, float b) { return std::abs (a) < std::abs (b); };
    const float peak = std::abs (*std::max_element (response.begin(), tail, magnitude));
    const float tailPeak = std::abs (*std::max_element (tail, response.end(), magnitude));
    // A Q 40 Band Pass or Notch at 10 Hz rings for longer than the response is measured: it need only be decaying.
    const bool ringsOn = frequency == 10.0 && q == 40.0 && (s == Shape::Notch || s == Shape::BandPass);
    REQUIRE (tailPeak < (ringsOn ? 0.1f * peak : 1.0e-4f));
}

TEST_CASE ("Band Pass and Notch match their analog targets up to Nyquist at every whole-order Slope", "[response]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE (20.0, 200.0, 2000.0, 9000.0, 15000.0, 20000.0);
    const double q = GENERATE (0.1, std::sqrt (0.5), 2.0, 10.0, 40.0);
    const Shape s = GENERATE (Shape::BandPass, Shape::Notch);
    // Band Pass is of order Slope / 6, Notch of order Slope / 12.
    const int order = GENERATE (range (1, 17));
    if (frequency > 0.91 * sampleRate / 2.0 || (s == Shape::Notch && order > 8))
        return;

    // Neither has Gain, so a stored Gain must not show.
    const double slope = (s == Shape::Notch ? 12.0 : 6.0) * order;
    const auto response = responseOf (sampleRate, shape (s, frequency, 9.0, q, slope));
    const auto tolerance = bandTolerance (s, sampleRate, frequency, order);
    const double twelfth = std::exp2 (1.0 / 12.0);
    const auto target = [&] (double at) { return s == Shape::Notch ? notchDb (at, frequency, order, q) : bandPassDb (at, frequency, order, q); };

    for (double f : test::frequenciesUpToNyquist (sampleRate, 64))
    {
        const double lowest = std::min ({ target (f / twelfth), target (f), target (f * twelfth) });
        const double highest = std::max ({ target (f / twelfth), target (f), target (f * twelfth) });
        const double measured = test::magnitudeDb (response, f, sampleRate);

        CAPTURE (sampleRate, frequency, order, q, static_cast<int> (s), f, target (f), measured);
        REQUIRE (measured <= std::max (highest, -60.0) + tolerance.above);
        if (lowest > -24.0)
            REQUIRE (measured >= lowest - tolerance.below);
    }
}

TEST_CASE ("All Pass is flat and turns the phase by 90 degrees per order at Frequency, matching the analog phase below it", "[response]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double frequency = GENERATE (20.0, 200.0, 2000.0, 9000.0, 15000.0, 20000.0);
    const double q = GENERATE (0.1, std::sqrt (0.5), 2.0, 10.0, 40.0);
    const int order = GENERATE (range (1, 17));
    if (frequency > 0.91 * sampleRate / 2.0)
        return;

    const auto response = responseOf (sampleRate, shape (Shape::AllPass, frequency, 9.0, q, 6.0 * order));
    const auto wrappedDegrees = [] (double radians) { return std::remainder (radians, 2.0 * std::numbers::pi) * 180.0 / std::numbers::pi; };
    const double tolerance = allPassToleranceDegrees (sampleRate, frequency, order);
    CAPTURE (sampleRate, frequency, order, q);

    CHECK (std::abs (wrappedDegrees (test::phase (response, frequency, sampleRate) - allPassPhase (frequency, frequency, order, q))) < 0.1);
    for (double f : test::frequenciesUpToNyquist (sampleRate, 64))
    {
        CAPTURE (f);
        REQUIRE (std::abs (test::magnitudeDb (response, f, sampleRate)) < 0.01);
        // Wrapped phase can't show an error beyond 180 degrees, so the bound holds where it is smaller.
        if (f <= frequency && tolerance < 180.0)
            REQUIRE (std::abs (wrappedDegrees (test::phase (response, f, sampleRate) - allPassPhase (f, frequency, order, q))) <= tolerance);
    }
}

TEST_CASE ("A steep Band Pass's response moves smoothly as Frequency or Q crosses where its upper sections are held", "[response]")
{
    // Swept in steps of 5 Hz in Frequency, or 0.2% in Q, the response changes evenly from step to step,
    // whether or not an upper section is held near Nyquist: no step stands out from the ones on either
    // side (the second difference, in dB, stays small), so the design has no jumps to click on. A steep
    // skirt may still move by a fraction of a dB per step.
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double q = GENERATE (0.1, std::sqrt (0.5), 2.0);
    const int order = GENERATE (5, 16);
    const bool sweepQ = GENERATE (false, true);
    CAPTURE (sampleRate, q, order, sweepQ);
    const double nyquist = sampleRate / 2.0;
    const double probes[] = { 0.2 * nyquist, 0.6 * nyquist, 0.8 * nyquist, 0.92 * nyquist, 0.98 * nyquist };
    std::array<std::array<double, std::size (probes)>, 3> last {}; // the last three steps' responses
    // Frequency from 0.6 to 1.2 x Nyquist, across the hold at 0.95; Q from half to twice q.
    const int steps = sweepQ ? 700 : static_cast<int> (0.6 * nyquist / 5.0);
    for (int step = 0; step < steps; ++step)
    {
        const double frequency = sweepQ ? 0.9 * nyquist : 0.6 * nyquist + 5.0 * step;
        const double bandQ = sweepQ ? q * 0.5 * std::pow (1.002, step) : q;
        CAPTURE (frequency, bandQ);
        BandShape band { .shape = Shape::BandPass, .slope = 6.0 * order, .frequency = frequency, .q = bandQ };
        std::rotate (last.begin(), last.begin() + 1, last.end());
        bandResponseDb (band, probes, last[2].data(), static_cast<int> (std::size (probes)), sampleRate);
        if (step < 2)
            continue;
        // Deep in the stopband the dB values are numerical noise. The limit sits between the smoothest
        // design's worst (0.26 dB) and a design that jumps where a section is held (1.3 dB).
        for (size_t i = 0; i < std::size (probes); ++i)
            if (std::max ({ last[0][i], last[1][i], last[2][i] }) > -100.0)
                REQUIRE (std::abs (last[0][i] - 2.0 * last[1][i] + last[2][i]) < 0.6);
    }
}

TEST_CASE ("High Cut and Band Pass at Q 40 and low Frequency match their analog targets at 96 and 192 kHz", "[response]")
{
    // Their poles sit so close to z = 1 here that a design whose arithmetic cancels there, scaled by the
    // resonance's Q^2, is off by many dB. The response is read as the response test above reads it, and
    // must move smoothly: a Frequency 1e-9 away sounds the same.
    const double sampleRate = GENERATE (96000.0, 192000.0);
    const Shape s = GENERATE (Shape::HighCut, Shape::BandPass);
    const int order = GENERATE (range (1, 17));
    const double q = 40.0;
    const double twelfth = std::exp2 (1.0 / 12.0);
    for (int i = 0; i <= 40; ++i)
    {
        const double frequency = 10.0 * std::exp2 (i / 20.0);
        const auto tolerance = s == Shape::HighCut ? cutTolerance (s, sampleRate, frequency, q) : bandTolerance (s, sampleRate, frequency, order);
        const auto target = [&] (double at) { return s == Shape::HighCut ? cutDb (at, frequency, order, q, false) : bandPassDb (at, frequency, order, q); };
        auto at = test::frequenciesUpToNyquist (sampleRate, 64);
        for (double multiple : { 0.5, 1.0, 2.0, 4.0 })
            if (multiple * frequency >= 10.0)
                at.push_back (multiple * frequency);

        BandShape band { .shape = s, .slope = 6.0 * order, .frequency = frequency, .q = q };
        std::vector<double> measured (at.size()), nudged (at.size());
        bandResponseDb (band, at.data(), measured.data(), static_cast<int> (at.size()), sampleRate);
        band.frequency = frequency * (1.0 + 1.0e-9);
        bandResponseDb (band, at.data(), nudged.data(), static_cast<int> (at.size()), sampleRate);

        for (size_t k = 0; k < at.size(); ++k)
        {
            const double f = at[k];
            const double lowest = std::min ({ target (f / twelfth), target (f), target (f * twelfth) });
            const double highest = std::max ({ target (f / twelfth), target (f), target (f * twelfth) });
            CAPTURE (sampleRate, frequency, order, static_cast<int> (s), f, target (f), measured[k], nudged[k]);
            REQUIRE (measured[k] <= std::max (highest, -60.0) + tolerance.above);
            if (lowest > -24.0)
                REQUIRE (measured[k] >= lowest - tolerance.below);
            if (target (f) > -60.0)
                REQUIRE (std::abs (nudged[k] - measured[k]) < 1.0e-3);
        }
    }
}

TEST_CASE ("structureOf turns a Slope into a whole order: each Shape's least, at most 96 dB/oct, a half order up, Brickwall for the Cuts only")
{
    const auto [shape, slope, brickwall, expectedOrder] = GENERATE (table<Shape, double, bool, int> ({
        { Shape::Bell,     48.0, false, 0  },
        { Shape::Bell,     48.0, true,  0  },
        { Shape::FlatTilt, 48.0, false, 0  },
        { Shape::LowCut,   0.0,  false, 0  },
        { Shape::LowCut,   2.9,  false, 0  },
        { Shape::LowCut,   3.0,  false, 1  },
        { Shape::LowCut,   -12.0, false, 0  },
        { Shape::HighCut,  9.0,  false, 2  },
        { Shape::LowCut,   96.0, false, 16 },
        { Shape::HighCut,  200.0, false, 16 },
        { Shape::LowCut,   12.0, true, 32 },
        { Shape::HighCut,  0.0,  true, 32 },
        { Shape::Notch,    24.0, true, 2  },
        { Shape::Notch,    0.0,  false, 1  },
        { Shape::Notch,    17.9, false, 1  },
        { Shape::Notch,    18.0, false, 2  },
        { Shape::Notch,    96.0, false, 8  },
        { Shape::BandPass, 0.0,  false, 0  },
        { Shape::LowShelf, 0.0,  false, 1  },
        { Shape::TiltShelf, 200.0, false, 16 },
        { Shape::AllPass,  6.0,  false, 1  },
    }));
    const auto structure = structureOf ({ .shape = shape, .slope = slope, .brickwall = brickwall });
    CAPTURE (static_cast<int> (shape), slope, brickwall, expectedOrder, static_cast<int> (structure.shape), structure.order);
    CHECK (static_cast<int> (structure.shape) == static_cast<int> (shape));
    CHECK (structure.order == expectedOrder);
}

TEST_CASE ("designBand holds Gain to +/-30 dB, a Cascade glide takes its target's section count, and an empty cascade passes")
{
    constexpr double sampleRate = 48000.0;
    const auto bell = [sampleRate] (double gain) {
        return designBand ({ .shape = Shape::Bell, .gain = gain, .frequency = 1000.0, .q = 1.0 }, sampleRate);
    };

    // Bell and LowShelf at Gains past the limit design exactly as at the limit, section for section.
    const auto bellAt40 = bell (40.0), bellAt30 = bell (30.0), bellAt45Neg = bell (-45.0), bellAt30Neg = bell (-30.0);
    CHECK (bellAt40.count == bellAt30.count);
    CHECK (bellAt45Neg.count == bellAt30Neg.count);
    const auto sameSections = [&] (const Cascade& a, const Cascade& b) {
        for (int i = 0; i < b.count; ++i)
        {
            CHECK (a.sections[static_cast<size_t> (i)].b0 == b.sections[static_cast<size_t> (i)].b0);
            CHECK (a.sections[static_cast<size_t> (i)].b1 == b.sections[static_cast<size_t> (i)].b1);
            CHECK (a.sections[static_cast<size_t> (i)].b2 == b.sections[static_cast<size_t> (i)].b2);
            CHECK (a.sections[static_cast<size_t> (i)].a1 == b.sections[static_cast<size_t> (i)].a1);
            CHECK (a.sections[static_cast<size_t> (i)].a2 == b.sections[static_cast<size_t> (i)].a2);
        }
    };
    sameSections (bellAt40, bellAt30);
    sameSections (bellAt45Neg, bellAt30Neg);
    const auto shelfAt40 = designBand ({ .shape = Shape::LowShelf, .slope = 12.0, .gain = 40.0, .frequency = 1000.0, .q = 1.0 }, sampleRate);
    const auto shelfAt30 = designBand ({ .shape = Shape::LowShelf, .slope = 12.0, .gain = 30.0, .frequency = 1000.0, .q = 1.0 }, sampleRate);
    CHECK (shelfAt40.count == shelfAt30.count);
    sameSections (shelfAt40, shelfAt30);

    // Gain just inside the limit designs differently: the hold is at +/-30 dB, not tighter.
    const auto bellAt29 = bell (29.9);
    bool bellDiffers = false;
    for (int i = 0; i < bellAt30.count && !bellDiffers; ++i)
    {
        const auto& a = bellAt29.sections[static_cast<size_t> (i)];
        const auto& b = bellAt30.sections[static_cast<size_t> (i)];
        bellDiffers = a.b0 != b.b0 || a.b1 != b.b1 || a.b2 != b.b2 || a.a1 != b.a1 || a.a2 != b.a2;
    }
    CHECK (bellDiffers);

    // A glide takes its target's section count: each section is the interpolation of its own two.
    const auto from = designBand ({ .shape = Shape::LowCut, .slope = 48.0, .frequency = 1000.0, .q = 1.0 }, sampleRate);
    const auto to = designBand ({ .shape = Shape::LowCut, .slope = 12.0, .frequency = 1000.0, .q = 1.0 }, sampleRate);
    REQUIRE (from.count > to.count);
    const auto middle = interpolate (from, to, 0.5);
    CHECK (middle.count == to.count);
    for (int i = 0; i < to.count; ++i)
    {
        const auto expected = interpolate (from.sections[static_cast<size_t> (i)], to.sections[static_cast<size_t> (i)], 0.5);
        const auto& actual = middle.sections[static_cast<size_t> (i)];
        CHECK (actual.b0 == expected.b0);
        CHECK (actual.b1 == expected.b1);
        CHECK (actual.b2 == expected.b2);
        CHECK (actual.a1 == expected.a1);
        CHECK (actual.a2 == expected.a2);
    }
    CHECK (interpolate (to, from, 0.5).count == from.count);

    // An empty cascade passes exactly 1.0 + 0i.
    const auto silent = responseAt (Cascade {}, 1000.0, 48000.0);
    CHECK (silent.real() == 1.0);
    CHECK (silent.imag() == 0.0);
}
