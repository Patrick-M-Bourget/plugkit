// What besselI0 gives, the Kaiser window's Bessel function: exactly 1 at 0, even in x, and the known values comp1's
// dyn-lab tests pin (tools/dyn-lab/test_dynlab.py, BesselI0), each worked out to 20 digits.

#include "plugkit/Bessel.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <utility>

using plugkit::besselI0;

TEST_CASE ("besselI0 is exactly 1 at 0 and even in x")
{
    // The series only sees x², so I0(0) is exactly 1 and I0(-x) is exactly I0(x).
    CHECK (besselI0 (0.0) == 1.0);
    for (const double x : { 1.0, 5.0, 20.0 })
        CHECK (besselI0 (-x) == besselI0 (x));
}

TEST_CASE ("besselI0 matches known values, and the Kaiser betas Oversampling and a true-peak estimator window with")
{
    const std::pair<double, double> known[] {
        { 0.5, 1.0634833707413235193 },
        { 1.0, 1.2660658777520083356 },
        { 5.0, 27.239871823604446895 },
        { 10.0, 2815.7166284662544715 },
        { 20.0, 43558282.559553533272 },
        { 50.0, 2.9325537838493363267e20 },
        // comp1's TRUE_PEAK_BETA, 6, and Oversampling's Kaiser beta, 0.1102 × (100 - 8.7).
        { 6.0, 67.234406976477975326 },
        { 0.1102 * (100.0 - 8.7), 2984.2185776558968250 },
    };
    for (const auto& [x, expected] : known)
    {
        CAPTURE (x);
        CHECK (std::abs (besselI0 (x) / expected - 1.0) < 1.0e-14);
    }
}
