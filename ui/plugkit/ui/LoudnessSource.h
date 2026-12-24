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
    // Only processing changes within measured audio affect the pass.
    virtual bool settingsChangedDuringPass() const { return false; }
    enum class GainState { unavailable, minimum, adjustable, maximum };
    virtual GainState loudnessGainState() const { return GainState::unavailable; }

    virtual bool canPauseLoudness() const { return false; }
    virtual void pauseLoudness (bool /*paused*/) {}
    virtual bool loudnessPaused() const { return false; }
};

} // namespace plugkit::ui
