#pragma once

// New in plugkit, lifted from comp1's engine/include/comp1/TransferCurve.h (comp1 at 754016a): the Transfer Curve,
// unchanged, in namespace plugkit::dynamics. comp1's curveOf and playedCurveOf, which read its Settings, stay in comp1.
//
// The Gain Reduction a compressor's gain computer asks for at a Detection Level, from Threshold, Ratio, Knee and
// Range. A plugin's editor can draw its curve from the same function its engine plays.

namespace plugkit::dynamics
{

// The settings the gain computer reads.
struct Curve
{
    double thresholdDb = 0.0;
    double inverseRatio = 1.0; // 1/Ratio: 0 at ∞:1
    double kneeDb = 0.0;
    double rangeDb = 0.0;
};

// The Gain Reduction in dB the Transfer Curve asks for at a Detection Level in dB: Giannoulis, Massberg & Reiss's
// soft-knee curve (eq. 4; Detector.h names the paper) as the gain it takes off, unity below the Knee, 1/Ratio above it
// and a quadratic across it, capped at Range. Exactly 0 at 1:1 and below the Knee, -infinity dB (silence) included.
inline double gainReduction (double levelDb, const Curve& curve)
{
    const double over = levelDb - curve.thresholdDb;
    const double halfKnee = curve.kneeDb / 2.0;
    const double slope = 1.0 - curve.inverseRatio;
    double reduction = 0.0;
    if (over <= -halfKnee)
        return 0.0;
    if (over < halfKnee)
        reduction = slope * (over + halfKnee) * (over + halfKnee) / (2.0 * curve.kneeDb);
    else
        reduction = slope * over;
    return reduction < curve.rangeDb ? reduction : curve.rangeDb;
}

} // namespace plugkit::dynamics
