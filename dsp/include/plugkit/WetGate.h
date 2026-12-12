#pragma once

// New in plugkit, for delay1 (#157): the Gate (plugkit/Gate.h) on a wet signal, keyed by Key Source (plugkit/
// KeySource.h), so a delay's repeats stop when the part that keys them stops. No new stage: a GateStage given the wet
// signal as its audio, Detection Source External, and the key as its Sidechain:
//
//     gate.setSettings (wetGateSettings (on, thresholdDb, releaseMs), DetectionSource::External, {}, snap);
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

// The Gate's settings for a wet signal, as delay1 plays it: Gate Threshold and Gate Release its own, a hard gate that
// closes to silence, opening in 1 ms and holding 10 ms before Gate Release begins.
inline GateSettings wetGateSettings (bool on, double thresholdDb, double releaseMs)
{
    GateSettings gate;
    gate.on = on;
    gate.thresholdDb = thresholdDb;
    gate.releaseMs = releaseMs;
    gate.rangeDb = wetGateRangeDb;
    gate.attackMs = 1.0;
    gate.holdMs = 10.0;
    return gate;
}

} // namespace plugkit::dynamics
