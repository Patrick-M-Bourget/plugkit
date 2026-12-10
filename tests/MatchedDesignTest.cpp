// What MatchedDesign does: a section matched to the analog magnitude at chosen points, checked against the
// complex formula. The design clamps frequencies above 0.98 pi, so every frequency here stays below it.

#include "plugkit/MatchedDesign.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <complex>
#include <numbers>

using namespace plugkit;

namespace
{

constexpr double sampleRate = 48000.0;

const std::complex<double> expNeg (double w)
{
    return std::polar (1.0, -w);
}

double squaredDigital (const BiquadCoefficients& c, double w)
{
    const auto z = expNeg (w);
    const std::complex<double> num = c.b0 + c.b1 * z + c.b2 * z * z;
    const std::complex<double> den = 1.0 + c.a1 * z + c.a2 * z * z;
    return std::norm (num) / std::norm (den);
}

double magnitudeAt (const BiquadCoefficients& c, double frequency)
{
    return std::sqrt (squaredDigital (c, 2.0 * std::numbers::pi * frequency / sampleRate));
}

} // namespace

TEST_CASE ("Matched Design: analogSquared known values")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection lowPass2 { 0.0, 0.0, 1.0, 1.0, std::sqrt (2.0), 1.0 };
    CHECK_THAT (analogSquared (lowPass2, 0.0), WithinRel (1.0, 1.0e-9));
    CHECK_THAT (analogSquared (lowPass2, 1.0), WithinRel (0.5, 1.0e-9));

    const AnalogSection bell { 1.0, 2.0, 1.0, 1.0, 0.5, 1.0 };
    CHECK_THAT (analogSquared (bell, 1.0), WithinRel (16.0, 1.0e-9));
}

TEST_CASE ("Matched Design: matchSection matches at DC, the reference and Nyquist")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection section { 0.0, 0.0, 1.0, 1.0, std::sqrt (2.0), 1.0 };
    const double reference = 1000.0;
    const auto c = matchSection (section, reference, sampleRate);

    const double wReference = 2.0 * std::numbers::pi * reference / sampleRate;
    const double nyquist = 0.5 * sampleRate / reference;

    CHECK_THAT (squaredDigital (c, 0.0), WithinRel (analogSquared (section, 0.0), 1.0e-9));
    CHECK_THAT (squaredDigital (c, wReference), WithinRel (analogSquared (section, 1.0), 1.0e-9));
    CHECK_THAT (squaredDigital (c, std::numbers::pi), WithinRel (analogSquared (section, nyquist), 1.0e-9));
}

TEST_CASE ("Matched Design: matchSection with a match frequency of 3 kHz matches there, not at the reference")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection section { 0.0, 0.0, 1.0, 1.0, std::sqrt (2.0), 1.0 };
    const double reference = 1000.0;
    const auto c = matchSection (section, reference, sampleRate, 3000.0);

    const double wThree = 2.0 * std::numbers::pi * 3000.0 / sampleRate;
    const double wReference = 2.0 * std::numbers::pi * reference / sampleRate;

    CHECK_THAT (squaredDigital (c, wThree), WithinRel (analogSquared (section, 3.0), 1.0e-9));

    const double atReference = squaredDigital (c, wReference);
    const double analogAtReference = analogSquared (section, 1.0);
    CAPTURE (atReference, analogAtReference);
    CHECK (std::abs (atReference - analogAtReference) / analogAtReference > 1.0e-9);
}

TEST_CASE ("Matched Design: first-order matchSection matches at DC and Nyquist")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection section { 0.0, 0.0, 1.0, 0.0, 1.0, 1.0 };
    const double reference = 1000.0;
    const auto c = matchSection (section, reference, sampleRate);

    const double nyquist = 0.5 * sampleRate / reference;

    CHECK_THAT (squaredDigital (c, 0.0), WithinRel (analogSquared (section, 0.0), 1.0e-9));
    CHECK_THAT (squaredDigital (c, std::numbers::pi), WithinRel (analogSquared (section, nyquist), 1.0e-9));
}

TEST_CASE ("Matched Design: matchHighPass zeros at DC and its magnitude at the reference")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection secondOrder { 1.0, 0.0, 0.0, 1.0, std::sqrt (2.0), 1.0 };
    const auto c2 = matchHighPass (secondOrder, 1000.0, sampleRate);
    CHECK (c2.b0 + c2.b1 + c2.b2 == 0.0);
    CHECK_THAT (magnitudeAt (c2, 1000.0), WithinRel (std::sqrt (analogSquared (secondOrder, 1.0)), 1.0e-9));

    const AnalogSection firstOrder { 0.0, 1.0, 0.0, 0.0, 1.0, 1.0 };
    const auto c1 = matchHighPass (firstOrder, 1000.0, sampleRate);
    CHECK (c1.b0 + c1.b1 == 0.0);
    CHECK_THAT (magnitudeAt (c1, 1000.0), WithinRel (std::sqrt (analogSquared (firstOrder, 1.0)), 1.0e-9));
}

TEST_CASE ("Matched Design: matchHighPass at the geometric mean matches the Nyquist identity")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection section { 1.0, 0.0, 0.0, 1.0, std::sqrt (2.0), 1.0 };
    const double reference = 12000.0;
    const double nyquist = 0.5 * sampleRate / reference;

    const auto atReference = matchHighPass (section, reference, sampleRate, HighPassGain::atReference);
    const auto between = matchHighPass (section, reference, sampleRate, HighPassGain::betweenReferenceAndNyquist);

    const double hAtReferenceNyquist = magnitudeAt (atReference, 24000.0);
    const double analogNyquist = std::sqrt (analogSquared (section, nyquist));

    CAPTURE (hAtReferenceNyquist, analogNyquist);
    REQUIRE (std::abs (hAtReferenceNyquist - analogNyquist) / analogNyquist > 0.01);

    const double expected = std::sqrt (hAtReferenceNyquist * analogNyquist);
    CHECK_THAT (magnitudeAt (between, 24000.0), WithinRel (expected, 1.0e-9));
}

TEST_CASE ("Matched Design: matchNotch zeros on the unit circle and matches at DC")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection section { 1.0, 0.0, 1.0, 1.0, 0.1, 1.0 };
    const double reference = 1000.0;

    for (const double zeroFrequency : { 1000.0, 1100.0 })
    {
        const auto c = matchNotch (section, reference, sampleRate, zeroFrequency);
        const double wZero = 2.0 * std::numbers::pi * zeroFrequency / sampleRate;

        CAPTURE (zeroFrequency);
        CHECK (magnitudeAt (c, zeroFrequency) < 1.0e-12);
        CHECK_THAT (squaredDigital (c, 0.0), WithinRel (analogSquared (section, 0.0), 1.0e-9));
    }
}

TEST_CASE ("Matched Design: inverse swaps the poles and zeros")
{
    using Catch::Matchers::WithinRel;

    const AnalogSection bell { 1.0, 2.0, 1.0, 1.0, 0.5, 1.0 };
    const auto c = matchSection (bell, 1000.0, sampleRate);
    const auto inv = inverse (c);

    for (int i = 0; i < 10; ++i)
    {
        const double w = 0.2 + 0.3 * i;
        const double product = std::sqrt (squaredDigital (c, w)) * std::sqrt (squaredDigital (inv, w));
        CAPTURE (w);
        CHECK_THAT (product, WithinRel (1.0, 1.0e-12));
    }
}
