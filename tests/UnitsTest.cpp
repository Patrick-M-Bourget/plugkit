// What Units.h does on its own: the four conversions, so a wrong constant fails here rather than only as a helper.

#include "plugkit/Units.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
using namespace plugkit;

using Catch::Matchers::WithinAbs;

TEST_CASE ("Units: decibels and amplitude gain convert 20 dB per factor 10, both ways")
{
    CHECK_THAT (decibelsToGain (0.0), WithinAbs (1.0, 1e-12));
    CHECK_THAT (decibelsToGain (20.0), WithinAbs (10.0, 1e-12));
    CHECK_THAT (decibelsToGain (-20.0), WithinAbs (0.1, 1e-12));
    CHECK_THAT (decibelsToGain (-6.0), WithinAbs (0.501187233627272, 1e-12));

    CHECK_THAT (gainToDecibels (10.0), WithinAbs (20.0, 1e-4));
    CHECK_THAT (gainToDecibels (0.5), WithinAbs (-6.0206, 1e-4));

    for (const double db : { -120.0, -0.5, 0.0, 3.0, 24.0 })
        CHECK_THAT (gainToDecibels (decibelsToGain (db)), WithinAbs (db, 1e-12));
}

TEST_CASE ("Units: power converts 10 dB per factor 10")
{
    CHECK_THAT (powerToDecibels (100.0), WithinAbs (20.0, 1e-12));
    CHECK_THAT (powerToDecibels (0.01), WithinAbs (-20.0, 1e-12));

    for (const double g : { 0.5, 1.0, 10.0 })
        CHECK_THAT (powerToDecibels (g * g), WithinAbs (gainToDecibels (g), 1e-12));
}

TEST_CASE ("Units: the one-pole coefficient reaches 1 - 1/e after the time constant")
{
    for (const double timeConstant : { 1.0, 7.0, 48.0, 336.0 })
    {
        const double k = onePoleCoefficient (timeConstant);
        double x = 0.0;
        const int steps = static_cast<int> (timeConstant);
        for (int i = 0; i < steps; ++i)
            x += k * (1.0 - x);
        CHECK_THAT (x, WithinAbs (1.0 - 1.0 / std::exp (1.0), 1e-9));
    }

    CHECK_THAT (onePoleCoefficient (1.0), WithinAbs (1.0 - 1.0 / std::exp (1.0), 1e-12));
    CHECK (onePoleCoefficient (48.0) < onePoleCoefficient (7.0));
    CHECK (onePoleCoefficient (7.0) < onePoleCoefficient (1.0));
}

TEST_CASE ("Units: edges: zero gain is -infinity, zero time constant jumps at once")
{
    CHECK (std::isinf (gainToDecibels (0.0)));
    CHECK (gainToDecibels (0.0) < 0.0);

    CHECK (onePoleCoefficient (0.0) == 1.0);

    // Negative inputs are not pinned: gainToDecibels and onePoleCoefficient are only defined for
    // positive input. What they return is reported in the commit/test report.
}
