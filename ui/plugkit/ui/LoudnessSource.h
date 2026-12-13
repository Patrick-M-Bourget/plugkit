#pragma once

// New in plugkit, for limiter1's loudness meter: what the Loudness Meter reads, as an interface a plugin's processor
// implements over a loudness::Tap (Loudness.h).

#include "plugkit/Loudness.h"

namespace plugkit::ui
{

// The newest loudness reading, a way to restart it, and the Target it is judged against. A plugin's processor
// implements it from a loudness::Tap: readLoudness() keeps the Tap's newest reading (takeLatest()) and returns it,
// restartLoudness() asks the Tap to reset (askReset()). Read on the message thread.
class LoudnessSource
{
public:
    virtual ~LoudnessSource() = default;

    // The newest reading: the same one again until the audio thread measures another.
    virtual loudness::Reading readLoudness() = 0;
    // Starts Integrated loudness, Loudness Range and true peak again from the next audio.
    virtual void restartLoudness() = 0;
    // The Target in LUFS, or minus infinity when there is none (Target Off).
    virtual double loudnessTargetLufs() const = 0;
    // Pauses the measuring, every reading held as it stood, or goes on with it (the Loudness Panel's pause, as Pro-L 2's):
    // the Tap's setPaused(). A source that can't pause keeps measuring and says it isn't paused.
    virtual bool canPauseLoudness() const { return false; }
    virtual void pauseLoudness (bool /*paused*/) {}
    virtual bool loudnessPaused() const { return false; }
};

} // namespace plugkit::ui
