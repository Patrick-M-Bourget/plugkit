#pragma once

// New in plugkit, lifted from comp1's engine/src/Bessel.h (comp1 at fb13add): besselI0, unchanged, in namespace
// plugkit. The Kaiser window's Bessel function, which Oversampling's half-band filters are designed with, and which a
// true-peak estimator's interpolator can window with too.

namespace plugkit
{

// The modified Bessel function of the first kind, order 0, by its power series, as comp1's dyn-lab works it out
// (tools/dyn-lab/dynlab.py, bessel_i0).
inline double besselI0 (double x)
{
    double total = 1.0, term = 1.0;
    for (int k = 1; term > 1.0e-17 * total; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        total += term;
    }
    return total;
}

} // namespace plugkit
