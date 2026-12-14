#pragma once

// New in plugkit, for delay1: the Gate (plugkit/Gate.h) on a wet signal, keyed by Key Source (plugkit/KeySource.h), so
// a delay's repeats stop when the part that keys them stops. No new stage: a GateStage given the wet signal as its
// audio, Detection Source External, and the key as its Sidechain:
//
//     gate.setSettings (wetGateSettings (on, thresholdDb, releaseMs, holdMs), DetectionSource::External, {}, snap);
//     gate.process (wet, keyBlock (keySource, input, sidechain));
//
// It opens while the key's Held Level is at or over Gate Threshold and closes, after Gate Hold, over Gate Release, to
// silence. Keyed from the dry input, its own repeats never hold it open; with Key Source Sidechain and no sidechain
// connected it stays open, as the Gate does with External and no Sidechain. Off, it leaves the wet signal bit for bit.
// It never listens to the wet signal or the feedback path, so put it after the loop, on what is heard.

#include "plugkit/Gate.h"

namespace plugkit::dynamics
{

// How far the wet Gate lowers a closed wet signal, in dB: under any 24-bit or float playback's floor, so closed is
// silence.
inline constexpr double wetGateRangeDb = 200.0;

// Gate Hold on a wet signal unless the plugin sets one: 10 ms, long enough to ride over a key's gaps between cycles.
inline constexpr double wetGateDefaultHoldMs = 10.0;

// The Gate's settings for a wet signal: Gate Threshold, Gate Release and Gate Hold the plugin's own, a hard gate that
// closes to silence, opening in 1 ms. Gate Hold is how long it stays open after the key falls under Gate Threshold
// before Gate Release begins: delay1 keeps the default, and reverb1's gated sounds hold a tail open for longer.
// With automatic, Auto Gate (autoGateDistanceDb): Gate Threshold follows the key, and Gate Attack and Gate Release
// follow Gate Hold, thresholdDb and releaseMs then unused.
inline GateSettings wetGateSettings (bool on, double thresholdDb, double releaseMs, double holdMs = wetGateDefaultHoldMs,
                                     bool automatic = false)
{
    GateSettings gate;
    gate.on = on;
    gate.automatic = automatic;
    gate.thresholdDb = thresholdDb;
    gate.releaseMs = releaseMs;
    gate.rangeDb = wetGateRangeDb;
    gate.attackMs = 1.0;
    gate.holdMs = holdMs;
    return gate;
}

} // namespace plugkit::dynamics
