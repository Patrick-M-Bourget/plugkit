// What SquaredMagnitude does: the squared magnitude of a biquad polynomial on the unit circle, in real arithmetic.

#include "plugkit/SquaredMagnitude.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <complex>
#include <numbers>

using namespace plugkit;

static_assert ([] { SquaredMagnitude m; return m.p0 == 0.0 && m.p1 == 0.0 && m.p2 == 0.0; }());

namespace
{

const std::complex<double> expNeg (double w)
{
    return std::polar (1.0, -w);
}

} // namespace

TEST_CASE ("Squared Magnitude equals the closed form |c0 + c1 e^{-iw} + c2 e^{-2iw}|^2")
{
    using Catch::Matchers::WithinAbs;

    const double coefficients[][3] = { { 1.0, 0.0, 0.0 }, { 1.0, -1.8, 0.81 }, { 0.5, 0.2, -0.3 } };
    const double frequencies[] = { 0.0, std::numbers::pi / 4.0, std::numbers::pi / 2.0, 3.0 * std::numbers::pi / 4.0, std::numbers::pi };

    for (const auto& c : coefficients)
    {
        for (const double w : frequencies)
        {
            const auto expected = std::norm (std::complex<double> { c[0], 0.0 } + c[1] * expNeg (w) + c[2] * expNeg (2.0 * w));
            CAPTURE (c[0], c[1], c[2], w, expected);
            CHECK_THAT (SquaredMagnitude (c[0], c[1], c[2]).at (Phi (w)), WithinAbs (expected, 1.0e-12));
        }
    }
}
