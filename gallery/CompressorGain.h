#pragma once

#include "plugkit/TransferCurve.h"
#include <array>
#include <cmath>

namespace gallery::preview::makeup
{
// Comp1 AutoGain.h, evaluated on the gallery curve and stored controls.
struct TimingConstants
{
    double offsetDb, attack, release, cross, attackCurve, releaseCurve, autoReleaseFactor, heldDb, holdMs;
};

inline constexpr TimingConstants clean { -1.2690, -2.1654, 1.9583, 0.2911, -0.2014, -0.1824, 4.0, 3.5129, 6.6 };
inline constexpr TimingConstants vca { 0.9240, -0.5444, 0.5334, -0.0296, -0.0747, -0.0343, 4.55, 2.7740, 135.0 };
inline constexpr TimingConstants fet { 0.4186, -1.7589, 1.6848, 0.2602, -0.1775, -0.1390, 3.96, 4.8621, 11.6 };
inline constexpr TimingConstants opto { 0.4233, -1.4763, 0.9939, 0.0306, -0.0641, -0.0762, 4.55, 4.3769, 10.6 };

// Comp1 Style.h maps Vocal, Instrument, Bus and Drums back to the four characters.
inline constexpr std::array<TimingConstants, 8> byStyle { clean, vca, fet, opto, clean, opto, vca, fet };

inline constexpr double fastestAttackMs = 0.5, slowestAttackMs = 30.0;
inline constexpr double fastestReleaseMs = 20.0, slowestReleaseMs = 400.0;
inline constexpr double referenceAttackMs = 10.0, referenceReleaseMs = 100.0;

// The settings the estimate reads beyond the Transfer Curve: the target timing, in ms, and the Character.
struct Timing
{
    double attackMs = referenceAttackMs;
    double releaseMs = referenceReleaseMs;
    double holdMs = 0.0;
    bool autoRelease = false;
    size_t style = 0;
};

// The Timing Offset in dB, dyn-lab's timing_offset: how much higher than each reference level the estimate reads the
// Transfer Curve. A quadratic in a = ln(Attack / 10 ms) and r = ln(effective Release / 100 ms), each held at the grid's
// edge, the effective Release being Release times the Character's factor with Auto Release on; then Hold moves it
// toward the Character's held offset, 1 - exp(-Hold / its hold time) of the way, when that is higher: Hold only ever
// holds the crests harder.
inline double timingOffsetDb (const Timing& timing)
{
    const auto& k = byStyle.at (timing.style);
    const double releaseMs = timing.releaseMs * (timing.autoRelease ? k.autoReleaseFactor : 1.0);
    const double a = std::log (std::clamp (timing.attackMs, fastestAttackMs, slowestAttackMs)) - std::log (referenceAttackMs);
    const double r = std::log (std::clamp (releaseMs, fastestReleaseMs, slowestReleaseMs * k.autoReleaseFactor))
                     - std::log (referenceReleaseMs);
    double offsetDb = k.offsetDb + k.attack * a + k.release * r + k.cross * a * r + k.attackCurve * a * a + k.releaseCurve * r * r;
    if (timing.holdMs > 0.0 && k.heldDb > offsetDb)
        offsetDb += (k.heldDb - offsetDb) * (1.0 - std::exp (-timing.holdMs / k.holdMs));
    return offsetDb;
}

// Auto Gain's estimate in dB, dyn-lab's auto_gain: the Transfer Curve's average Gain Reduction over the reference levels,
// each read the Timing Offset higher. A fixed amount of arithmetic, with no allocation.
inline double estimateDb (const plugkit::dynamics::Curve& curve, const Timing& timing)
{
    const double offset = timingOffsetDb (timing);
    double sum = 0;
    for (int db = -40; db <= 0; db += 2)
        sum += plugkit::dynamics::gainReduction (db + offset, curve);
    return sum / 21;

}
}
