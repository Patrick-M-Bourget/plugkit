// What Biquad.h does on its own: interpolate's coefficients in order, isIdentity's exact equalities,
// and BiquadState::process against the difference equation.

#include "plugkit/Biquad.h"

#include <catch2/catch_test_macros.hpp>

using namespace plugkit;

TEST_CASE ("Biquad: interpolate at the ends and the middle")
{
    const BiquadCoefficients from { 0.5, 0.25, -0.125, 0.75, -0.5 };
    const BiquadCoefficients to { 1.5, -0.25, 0.375, -0.25, 0.5 };

    const auto at0 = interpolate (from, to, 0.0);
    CHECK (at0.b0 == from.b0);
    CHECK (at0.b1 == from.b1);
    CHECK (at0.b2 == from.b2);
    CHECK (at0.a1 == from.a1);
    CHECK (at0.a2 == from.a2);

    const auto at1 = interpolate (from, to, 1.0);
    CHECK (at1.b0 == to.b0);
    CHECK (at1.b1 == to.b1);
    CHECK (at1.b2 == to.b2);
    CHECK (at1.a1 == to.a1);
    CHECK (at1.a2 == to.a2);

    const auto atHalf = interpolate (from, to, 0.5);
    CHECK (atHalf.b0 == 1.0);
    CHECK (atHalf.b1 == 0.0);
    CHECK (atHalf.b2 == 0.125);
    CHECK (atHalf.a1 == 0.25);
    CHECK (atHalf.a2 == 0.0);
}

TEST_CASE ("Biquad: isIdentity")
{
    CHECK (isIdentity (BiquadCoefficients {}));
    CHECK (isIdentity (BiquadCoefficients { 1.0, 0.3, -0.2, 0.3, -0.2 }));

    CHECK_FALSE (isIdentity (BiquadCoefficients { 1.0 + 1.0e-15, 0.3, -0.2, 0.3, -0.2 }));
    CHECK_FALSE (isIdentity (BiquadCoefficients { 1.0, 0.3 + 1.0e-15, -0.2, 0.3, -0.2 }));
    CHECK_FALSE (isIdentity (BiquadCoefficients { 1.0, 0.3, -0.2 + 1.0e-15, 0.3, -0.2 }));
}

TEST_CASE ("Biquad: identity kept under interpolate")
{
    const BiquadCoefficients from { 1.0, 0.3, -0.2, 0.3, -0.2 };
    const BiquadCoefficients to { 1.0, -1.7, 0.83, -1.7, 0.83 };

    for (int i = 0; i <= 10; ++i)
        CHECK (isIdentity (interpolate (from, to, i / 10.0)));

    CHECK (isIdentity (interpolate (from, to, 1.0 / 3.0)));
    CHECK (isIdentity (interpolate (from, to, 0.77)));
}

TEST_CASE ("Biquad: process follows the difference equation")
{
    const BiquadCoefficients c { 0.5, 0.25, 0.125, -0.5, 0.25 };
    const double x[8] = { 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 };

    BiquadState state;
    double yPrev = 0.0, yPrev2 = 0.0, xPrev = 0.0, xPrev2 = 0.0;
    for (int n = 0; n < 8; ++n)
    {
        // y[n] = b0 x[n] + b1 x[n-1] + b2 x[n-2] - a1 y[n-1] - a2 y[n-2], in plain doubles
        const double expected =
            c.b0 * x[n] + c.b1 * xPrev + c.b2 * xPrev2 - c.a1 * yPrev - c.a2 * yPrev2;

        CHECK (state.process (c, static_cast<float> (x[n])) == static_cast<float> (expected));

        xPrev2 = xPrev;
        xPrev = x[n];
        yPrev2 = yPrev;
        yPrev = expected;
    }
}

TEST_CASE ("Biquad: identity with a clear state passes input unchanged")
{
    const BiquadCoefficients identity { 1.0, 0.0, 0.0, 0.0, 0.0 };

    const float inputs[] = { 0.1f, -0.73f, 1.0f, 1.0e-30f };
    for (const float input : inputs)
    {
        BiquadState state;
        CHECK (state.process (identity, input) == input);
        CHECK (state.isClear ());
    }
}

TEST_CASE ("Biquad: isClear")
{
    BiquadState state;
    CHECK (state.isClear ());

    const BiquadCoefficients c { 0.5, 0.25, 0.125, -0.5, 0.25 };

    state.process (c, 1.0f);
    CHECK_FALSE (state.isClear ());

    state.process (c, 0.0f);
    state.process (c, 0.0f);

    REQUIRE (state.s1 == 0.0);
    REQUIRE (state.s2 == -0.0625);
    CHECK_FALSE (state.isClear ());

    state = {};
    CHECK (state.isClear ());
}
