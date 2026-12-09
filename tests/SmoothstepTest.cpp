// What smoothstep does on its own: clamped to [0, 1], then the cubic x * x * (3 - 2x): 0 at 0, 1 at 1 and
// symmetric about 0.5, with a zero slope at either end.

#include "plugkit/Smoothstep.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using namespace plugkit;
using Catch::Matchers::WithinAbs;

TEST_CASE ("Smoothstep: 0 at 0, 1 at 1, and its known values in between")
{
    CHECK (smoothstep (0.0) == 0.0);
    CHECK (smoothstep (1.0) == 1.0);
    CHECK (smoothstep (0.5) == 0.5);

    CHECK_THAT (smoothstep (0.25), WithinAbs (0.15625, 1.0e-15));
    CHECK_THAT (smoothstep (0.75), WithinAbs (0.84375, 1.0e-15));
    CHECK_THAT (smoothstep (0.1), WithinAbs (0.028, 1.0e-15));
}

TEST_CASE ("Smoothstep: clamped outside 0 to 1")
{
    CHECK (smoothstep (-1.0) == 0.0);
    CHECK (smoothstep (-1.0e-9) == 0.0);
    CHECK (smoothstep (-1.0e300) == 0.0);
    CHECK (smoothstep (2.0) == 1.0);
    CHECK (smoothstep (1.0 + 1.0e-9) == 1.0);
    CHECK (smoothstep (1.0e300) == 1.0);

    CHECK (smoothstep (-std::numeric_limits<double>::infinity()) == 0.0);
    CHECK (smoothstep (std::numeric_limits<double>::infinity()) == 1.0);
}

TEST_CASE ("Smoothstep: symmetric about the middle and rising")
{
    double previous = -1.0;
    for (double x = 0.0; x <= 1.0; x += 0.01)
    {
        CHECK_THAT (smoothstep (x) + smoothstep (1.0 - x), WithinAbs (1.0, 1.0e-15));
        CHECK (smoothstep (x) >= previous);
        previous = smoothstep (x);
    }
}

TEST_CASE ("Smoothstep: no corner at either end")
{
    const double h = 1.0e-4;
    CHECK (smoothstep (h) / h < 1.0e-3);
    CHECK ((1.0 - smoothstep (1.0 - h)) / h < 1.0e-3);

    CHECK_THAT ((smoothstep (0.5 + h) - smoothstep (0.5 - h)) / (2.0 * h), WithinAbs (1.5, 1.0e-6));
}
