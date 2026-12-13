#pragma once

// New in plugkit, for limiter1's Inflate (#215): a waveshaper that raises the level of everything under full scale
// without passing it, for density before the limiter, in the spirit of the Oxford Inflator. In plugkit::saturation.
//
// The curve adds a bump to the line under full scale and leaves it alone at and above full scale:
//
//     f(s) = s + k * (w1 * b1(s) + w2 * b2(s))   for |s| < 1,   f(s) = s otherwise,
//
// with b1(s) = s(1 - s²)² and b2(s) = s³(1 - s²)², each scaled to peak at 1. Both are odd and meet the line with its
// slope at full scale, so the curve is odd, C¹ at ±1 and smooth inside. b1 lifts low levels most (it peaks at 0.45 of
// full scale), b2 the levels near full scale (it peaks at 0.65). Curve moves the weights between them: -1 is all b1,
// which lifts the quiet parts most, +1 all b2, which works near full scale and leaves the quiet parts nearly as they
// are, 0 an even mix. k is Effect times
// mostLift, the largest bump that keeps the curve rising at every Curve, so it never folds back and never takes an
// input under full scale over it. Effect 0 passes every sample through bit for bit.
//
// A polynomial of degree 5 under full scale, its harmonics run to the fifth; run it oversampled (4x keeps a 10 kHz
// tone's clear of the host's band).

#include "plugkit/Glide.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace plugkit::saturation
{

class Inflate
{
public:
    // b1's and b2's peaks: at s = 1/√5 and s = √(3/7).
    static double lowPeak() { return 1.0 / std::sqrt (5.0) * 0.64; }
    static double highPeak()
    {
        const double x = 3.0 / 7.0;
        return std::sqrt (x) * x * (1.0 - x) * (1.0 - x);
    }

    // The largest k that keeps f rising at every Curve: b2's steepest fall, scaled, is the worst, -4.62 at
    // s² ≈ 0.769, so 0.2 leaves room.
    static constexpr double mostLift = 0.2;

    // The curve at Effect effect (0 to 1) and Curve curve (-1 to 1).
    static double transfer (double s, double effect, double curve)
    {
        const double a = std::abs (s);
        if (a >= 1.0 || effect <= 0.0)
            return s;
        const double x = s * s;
        const double fall = (1.0 - x) * (1.0 - x);
        const double w1 = (1.0 - curve) * 0.5, w2 = (1.0 + curve) * 0.5;
        const double bump = s * fall * (w1 / lowPeak() + w2 * x / highPeak());
        return s + effect * mostLift * bump;
    }

    // Prepares numChannels channels at sampleRate, the rate it runs at (oversampled, if it is), with the current
    // settings in force at once.
    void prepare (double sampleRate, int /*numChannels*/)
    {
        const double timeConstant = glideTimeConstantSeconds * sampleRate;
        effect.configure (timeConstant, dynamics::arrivalTolerance);
        curve.configure (timeConstant, dynamics::arrivalTolerance);
        effect.reset (effectTarget);
        curve.reset (curveTarget);
    }

    // Effect, 0 to 1, and Curve, -1 to 1, gliding there, or at once with snap.
    void set (double newEffect, double newCurve, bool snap)
    {
        effectTarget = std::clamp (newEffect, 0.0, 1.0);
        curveTarget = std::clamp (newCurve, -1.0, 1.0);
        dynamics::glideTo (effect, effectTarget, snap);
        dynamics::glideTo (curve, curveTarget, snap);
    }

    // Whether it passes every sample through as it stands: Effect at 0 and settled.
    bool isPassingThrough() const { return effect.isSettled() && effect.value() == 0.0; }

    // Shapes numSamples of numChannels channels in place. Never allocates.
    void process (double* const* channels, int numChannels, int numSamples)
    {
        if (isPassingThrough() && curve.isSettled())
            return;
        for (int i = 0; i < numSamples; ++i)
        {
            const double e = effect.next(), c = curve.next();
            for (int ch = 0; ch < numChannels; ++ch)
                channels[ch][i] = transfer (channels[ch][i], e, c);
        }
    }

private:
    Smoother effect, curve;
    double effectTarget = 0.0, curveTarget = 0.0;
};

} // namespace plugkit::saturation
