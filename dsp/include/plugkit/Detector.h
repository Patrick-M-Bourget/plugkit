#pragma once

// New in plugkit, lifted from comp1's engine/src/Clean.h (comp1 at 754016a): its detector, unchanged, in namespace
// plugkit::dynamics. comp1's Clean Character puts it together with the Transfer Curve (plugkit/TransferCurve.h).
//
// A feedforward detector after Giannoulis, Massberg & Reiss (2012), "Digital Dynamic Range Compressor Design — A
// Tutorial and Analysis", as comp1's dyn-lab models it (comp1's tools/dyn-lab/USAGE.md). Kept apart from the gain
// computer, so a plugin's own detector can step by its own rule and still branch, hold and auto-release as this one
// does.

#include "plugkit/AutoRelease.h"

#include <cmath>

namespace plugkit::dynamics
{

// The settings the detector reads, at the sample rate.
struct Timing
{
    double attackPole = 0.0;  // each a one-pole coefficient that covers 1 - 1/e of a step in its time
    double releasePole = 0.0;
    int holdSamples = 0;
};

// A one-pole coefficient that covers 1 - 1/e of a step in ms milliseconds at sampleRate.
inline double pole (double ms, double sampleRate) { return std::exp (-1000.0 / (ms * sampleRate)); }

inline Timing timing (double attackMs, double releaseMs, double holdMs, double sampleRate)
{
    return { .attackPole = pole (attackMs, sampleRate),
             .releasePole = pole (releaseMs, sampleRate),
             .holdSamples = static_cast<int> (std::lround (holdMs * sampleRate / 1000.0)) };
}

// The paper's smooth branching peak detector (eq. 12), in the log domain on the gain computer's output: it smooths the
// Gain Reduction asked for, rising with Attack and falling with Release, each one pole. Hold keeps the Gain Reduction
// where it is for Hold whenever it stops rising, before Release begins; a rise at any point, mid-Attack included,
// restarts it. Not the decoupled detector (eq. 17), whose Release runs through the attack pole too, so gain comes back
// more slowly than Release says. Release takes its pole from Auto Release, which hears every sample; Hold runs first
// either way.
class Detector
{
public:
    void prepare (double sampleRate) { autoRelease.prepare (sampleRate); }

    void reset()
    {
        gainReductionDb = 0.0;
        held = 0;
        autoRelease.reset();
    }

    // At the start of each run: Auto Release moves on by the run just heard (AutoRelease::startRun).
    void startRun (double releaseMs, bool autoReleaseOn) { autoRelease.startRun (releaseMs, autoReleaseOn); }

    // Takes the Gain Reduction asked for, in dB, and returns the one to apply.
    double process (double wantedDb, const Timing& t)
    {
        return process (wantedDb, t, [wantedDb] (double previousDb, double k) { return k * previousDb + (1.0 - k) * wantedDb; });
    }

    // The same, with each step that moves the Gain Reduction worked out by step (previous Gain Reduction in dB, pole)
    // in place of the one pole: a detector that is fed back steps by its loop, branching and holding here as the one
    // pole does.
    template <typename Step>
    double process (double wantedDb, const Timing& t, Step&& step)
    {
        autoRelease.hear (wantedDb > 0.0);
        double k = autoRelease.release (t.releasePole);
        if (wantedDb > gainReductionDb)
        {
            held = 0;
            k = t.attackPole;
        }
        else if (held < t.holdSamples)
        {
            ++held;
            return gainReductionDb;
        }
        gainReductionDb = step (gainReductionDb, k);
        return gainReductionDb;
    }

private:
    double gainReductionDb = 0.0;
    int held = 0;
    AutoRelease autoRelease;
};

} // namespace plugkit::dynamics
