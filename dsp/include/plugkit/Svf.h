#pragma once

// New in plugkit: a state-variable filter that can be moved every sample. One step gives low-pass, band-pass,
// high-pass, notch, peak and allpass outputs at once, and a mix of them gives a bell or a shelf. Topology-preserving
// (zero-delay feedback), in Andrew Simper's form of the trapezoidal SVF: the analogue filter's two integrators
// discretised by the trapezoidal rule with the corner prewarped. Its response is the analogue prototype's with
// frequency warped by tan (pi f / fs), so it matches the prototype exactly at the corner, and its states are the
// integrators' own, which keeps it stable however fast the frequency, Q or gain move. A Biquad swept every sample can
// blow up; this can't.
//
// The prototypes, with p = s / wc and k = 1 / Q, over D = p^2 + k p + 1:
//   low-pass 1 / D, band-pass k p / D (0 dB at the centre), high-pass p^2 / D, notch (p^2 + 1) / D,
//   peak (1 - p^2) / D (the low-pass less the high-pass), allpass (p^2 - k p + 1) / D.
// And with A = 10^(dB / 40), so the gain at the centre or on the shelf is the dB asked for:
//   bell (p^2 + k A p + 1) / (p^2 + (k / A) p + 1),
//   low shelf A (p^2 + k sqrt(A) p + A) / (A p^2 + k sqrt(A) p + 1),
//   high shelf A (A p^2 + k sqrt(A) p + 1) / (p^2 + k sqrt(A) p + A).

#include "OnePole.h"

#include <algorithm>
#include <cmath>

namespace plugkit
{

enum class SvfShape
{
    lowPass,
    bandPass,
    highPass,
    notch,
    peak,
    allPass,
    bell,
    lowShelf,
    highShelf,
};

// The lowest Q: k = 1 / Q grows without bound as Q falls to 0, so a Q asked for below this sits here.
inline constexpr double lowestSvfQ = 0.025;

// An SVF's coefficients for one setting: the step's a1, a2, a3 and k, and the mix of input, band and low outputs
// (m0, m1, m2) that gives the shape. Worked out again every sample to sweep it.
struct SvfCoefficients
{
    double a1 = 1.0, a2 = 0.0, a3 = 0.0;
    double k = 1.0;
    double m0 = 1.0, m1 = 0.0, m2 = 0.0; // passes the input unchanged
};

// The step's coefficients for integrator gain g and damping k.
inline SvfCoefficients svfCore (double g, double k)
{
    SvfCoefficients c;
    c.k = k;
    c.a1 = 1.0 / (1.0 + g * (g + k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}

// The coefficients for shape at frequency (Hz, clamped to [0, 0.4999 fs]), q (clamped to at least 0.025) and gain
// (dB, read by bell and the shelves only).
inline SvfCoefficients svf (SvfShape shape, double frequency, double q, double gainDb, double sampleRate)
{
    const double g = prewarpedGain (frequency, sampleRate);
    const double k = 1.0 / std::max (q, lowestSvfQ);
    const double A = std::pow (10.0, gainDb / 40.0);

    SvfCoefficients c;
    switch (shape)
    {
        case SvfShape::lowPass:   c = svfCore (g, k); c.m0 = 0.0; c.m1 = 0.0; c.m2 = 1.0; break;
        case SvfShape::bandPass:  c = svfCore (g, k); c.m0 = 0.0; c.m1 = k; c.m2 = 0.0; break;
        case SvfShape::highPass:  c = svfCore (g, k); c.m0 = 1.0; c.m1 = -k; c.m2 = -1.0; break;
        case SvfShape::notch:     c = svfCore (g, k); c.m0 = 1.0; c.m1 = -k; c.m2 = 0.0; break;
        case SvfShape::peak:      c = svfCore (g, k); c.m0 = -1.0; c.m1 = k; c.m2 = 2.0; break;
        case SvfShape::allPass:   c = svfCore (g, k); c.m0 = 1.0; c.m1 = -2.0 * k; c.m2 = 0.0; break;
        case SvfShape::bell:
        {
            const double kBell = k / A;
            c = svfCore (g, kBell);
            c.m0 = 1.0; c.m1 = kBell * (A * A - 1.0); c.m2 = 0.0;
            break;
        }
        case SvfShape::lowShelf:
            c = svfCore (g / std::sqrt (A), k);
            c.m0 = 1.0; c.m1 = k * (A - 1.0); c.m2 = A * A - 1.0;
            break;
        case SvfShape::highShelf:
            c = svfCore (g * std::sqrt (A), k);
            c.m0 = A * A; c.m1 = k * (1.0 - A) * A; c.m2 = 1.0 - A * A;
            break;
    }
    return c;
}

// Every output of one step. bell and the shelves are mixes, through process().
struct SvfOutputs
{
    double lowPass = 0.0;
    double bandPass = 0.0; // 0 dB at the centre
    double highPass = 0.0;
    double notch = 0.0;
    double peak = 0.0;
    double allPass = 0.0;
};

// One channel of an SVF: its two integrators' states.
struct SvfState
{
    double ic1 = 0.0, ic2 = 0.0;

    void reset() { ic1 = ic2 = 0.0; }

    bool isClear() const { return ic1 == 0.0 && ic2 == 0.0; }

    // The shape the coefficients were worked out for.
    double process (const SvfCoefficients& c, double x)
    {
        double v1 = 0.0, v2 = 0.0;
        tick (c, x, v1, v2);
        return c.m0 * x + c.m1 * v1 + c.m2 * v2;
    }

    float process (const SvfCoefficients& c, float x)
    {
        return static_cast<float> (process (c, static_cast<double> (x)));
    }

    // All six outputs, whichever shape the coefficients were worked out for (k is theirs, so a bell's or a shelf's
    // coefficients give the outputs of the core they set up).
    SvfOutputs step (const SvfCoefficients& c, double x)
    {
        double v1 = 0.0, v2 = 0.0;
        tick (c, x, v1, v2);
        const double band = c.k * v1;
        const double high = x - c.k * v1 - v2;
        return { v2, band, high, x - c.k * v1, v2 - high, x - 2.0 * c.k * v1 };
    }

private:
    void tick (const SvfCoefficients& c, double x, double& v1, double& v2)
    {
        const double v3 = x - ic2;
        v1 = c.a1 * ic1 + c.a2 * v3;
        v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
    }
};

} // namespace plugkit
