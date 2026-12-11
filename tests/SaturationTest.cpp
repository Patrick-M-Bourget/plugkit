// What the saturation module does (plugkit/Saturation.h), from what comp1's tests/engine/SaturationTest.cpp (comp1 at
// fb13add) checks of it through comp1's Engine: the shape is the line up to full scale and saturates toward 2, its
// residual and the residual's antiderivative agree with it, and the anti-aliased residual is exactly 0 for a signal
// at or under full scale, finite for any finite one, near-equal pairs included, and follows a signal it didn't
// saturate. Its aliasing is in AliasingTest.

#include "plugkit/Saturation.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <vector>

using namespace plugkit::saturation;

TEST_CASE ("The shape is exactly the line up to full scale, odd, and saturates toward 2")
{
    for (const double u : { 0.0, 0.25, -0.5, 0.999, 1.0, -1.0 })
        CHECK (shape (u) == u);
    for (const double u : { 1.5, 3.0, 10.0 })
    {
        CHECK (shape (-u) == -shape (u));
        CHECK (shape (u) > 1.0);
        CHECK (shape (u) < 2.0);
    }
    CHECK (std::abs (shape (40.0) - 2.0) < 1.0e-15);
}

TEST_CASE ("The shape leaves the line with its slope and curvature, so it is C2-smooth at full scale")
{
    constexpr double h = 1.0e-4;
    const double slope = (shape (1.0 + h) - shape (1.0)) / h;
    const double curvature = (shape (1.0 + 2.0 * h) - 2.0 * shape (1.0 + h) + shape (1.0)) / (h * h);
    CHECK (std::abs (slope - 1.0) < 1.0e-7);
    CHECK (std::abs (curvature) < 1.0e-3);
}

TEST_CASE ("The residual is the shape less the line, and the antiderivative's slope is the residual")
{
    for (const double u : { -6.0, -1.5, -1.0, -0.5, 0.0, 0.5, 1.0, 1.25, 2.0, 8.0 })
    {
        CAPTURE (u);
        CHECK (std::abs (residual (u) - (shape (u) - u)) < 1.0e-14);
        constexpr double h = 1.0e-5;
        const double slope = (residualAntiderivative (u + h) - residualAntiderivative (u - h)) / (2.0 * h);
        CHECK (std::abs (slope - residual (u)) < 1.0e-8);
    }
    CHECK (residualAntiderivative (0.5) == 0.0);
    CHECK (residualAntiderivative (-3.0) == residualAntiderivative (3.0));
    // Far out, ln cosh t never overflows: R stays finite where cosh would not.
    CHECK (std::isfinite (residualAntiderivative (1.0e3)));
    CHECK (std::isfinite (residualAntiderivative (1.0e150)));
}

TEST_CASE ("The anti-aliased residual is exactly 0 for any signal at or under full scale")
{
    AntiAliased adaa;
    const auto signal = plugkit::test::noise (1, 4096).front();
    for (const float x : signal)
        CHECK (adaa.process (2.0 * x) == 0.0);
    CHECK (adaa.process (1.0) == 0.0);
    CHECK (adaa.process (-1.0) == 0.0);
}

TEST_CASE ("The anti-aliased residual is the residual's average along the line from the last sample")
{
    AntiAliased adaa;
    adaa.process (1.5);
    const double out = adaa.process (3.0);
    // The average by the midpoint rule over 100000 steps, far finer than the check.
    constexpr int steps = 100000;
    double sum = 0.0;
    for (int i = 0; i < steps; ++i)
        sum += residual (1.5 + 1.5 * (i + 0.5) / steps);
    CHECK (std::abs (out - sum / steps) < 1.0e-9);
    // A steady signal gives the residual itself.
    AntiAliased steady;
    steady.process (2.5);
    CHECK (steady.process (2.5) == residual (2.5));
}

TEST_CASE ("The anti-aliased residual is finite for any finite signal, near-equal pairs and huge values included")
{
    AntiAliased adaa;
    const std::vector<double> drivenSamples { 1.0, 1.0 + 1.0e-12, 1.0 + 2.0e-12, 4.0, 4.0 + 1.0e-7, -4.0, 1.0e6, 1.0e6 + 1.0e-3, -1.0e12, 0.0 };
    for (const double u : drivenSamples)
    {
        CAPTURE (u);
        CHECK (std::isfinite (adaa.process (u)));
    }
    // Within equalWithin of the last sample, the residual is r at their midpoint.
    AntiAliased near;
    near.process (3.0);
    CHECK (near.process (3.0 + 1.0e-7) == residual ((3.0 + 1.0e-7 + 3.0) / 2.0));
}

TEST_CASE ("follow() leaves the state process() would, without working out a residual")
{
    AntiAliased followed, processed;
    followed.follow (2.0);
    processed.process (2.0);
    CHECK (followed.process (3.5) == processed.process (3.5));
}
