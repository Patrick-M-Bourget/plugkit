#pragma once

// New in plugkit, for a delay whose time is automated or synced; no eq1 or comp1 piece has a delay time that moves.
//
// What happens when a delay's time changes, in one of two modes:
// - Glide: the time moves to the new one through a Smoother (a critically damped glide, glideSeconds its time
//   constant), so the repeats bend in pitch as a tape echo's do while it moves, and none clicks.
// - Crossfade: a second read jumps to the new time and the output crossfades from the old read to it, as plugkit's
//   Crossfade does (a share gliding from 0 to 1 over plugkit's glide time constant, each sample (1 - share) of the old
//   and share of the new). Each read stays at its own time, so nothing bends in pitch, and the jump makes no click.
//   Once the share settles at 1 the output is the new read alone, exactly as a line set to the new time. A time
//   that changes while a crossfade runs waits for it to finish, then crossfades on from there.
//
// A synced time (syncedDelaySamples) follows the tempo the same way: when the host's tempo changes, the new length
// of the Note Value becomes the target at that block's start, and moves there by the mode in force, a bend in Glide
// and a clean jump in Crossfade.
//
// Times are in samples, counted as DelayLine::read() counts them: read before the sample is written, 1 the sample
// written last. One DelayTime serves every channel that shares the time.

#include "plugkit/DelayLine.h"
#include "plugkit/NoteValue.h"
#include "plugkit/Smoother.h"
#include "plugkit/Transport.h"

#include <cassert>

namespace plugkit
{

// In this order, which never changes, so a choice parameter can store the index.
enum class DelayTimeMode
{
    glide,
    crossfade
};

// Glide's time constant when none is set: a tenth of a second, so a time change sweeps like a tape echo's.
inline constexpr double defaultDelayGlideSeconds = 0.1;

// A synced delay time: the Note Value's length at the host's tempo (120 BPM when it gives none), in samples.
inline double syncedDelaySamples (NoteValue note, const Transport& transport, double sampleRate)
{
    return noteSamples (note, transport.tempo(), sampleRate);
}

class DelayTime
{
public:
    // Before the first sample, and whenever the sample rate changes: the time jumps to delaySamples.
    void prepare (double sampleRate, double delaySamples, double glideSeconds = defaultDelayGlideSeconds)
    {
        assert (sampleRate > 0.0 && glideSeconds > 0.0);
        // Within a millionth of a sample of the target the glide lands on it, and the share within a millionth of 1.
        glide.configure (glideSeconds * sampleRate, 1.0e-6);
        share.configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
        jumpTo (delaySamples);
    }

    // The mode from the next sample. A crossfade under way finishes first; a glide under way, switched to Crossfade,
    // crossfades from where it stands to the target.
    void setMode (DelayTimeMode newMode) { mode = newMode; }
    DelayTimeMode getMode() const { return mode; }

    // The time to move to, in samples, by the mode.
    void setTarget (double delaySamples)
    {
        target = delaySamples;
        if (! fading && mode == DelayTimeMode::glide)
            glide.setTarget (target);
    }
    double getTarget() const { return target; }

    // There at once, with no glide or crossfade.
    void jumpTo (double delaySamples)
    {
        target = now = delaySamples;
        glide.reset (now);
        share.reset (0.0);
        fading = false;
    }

    // On to the next sample: call once a sample, before reading it.
    void next()
    {
        if (! fading)
        {
            if (mode == DelayTimeMode::glide)
            {
                // A glide picks up from wherever the time is, as after a crossfade.
                if (glide.value() != now)
                    glide.reset (now);
                glide.setTarget (target);
                now = glide.next();
                return;
            }
            if (target == now)
                return;
            from = now;
            now = target;
            share.reset (0.0);
            share.setTarget (1.0);
            fading = true;
        }
        shareNow = share.next();
        if (share.isSettled())
            fading = false;
    }

    // The time read this sample: the glide's, or the time a crossfade moves to.
    double delay() const { return now; }
    // While a crossfade runs: the time it moves from, and the new read's share of the output this sample.
    bool isCrossfading() const { return fading; }
    double fadingFrom() const { return from; }
    double newShare() const { return fading ? shareNow : 1.0; }
    // Whether the time is at its target, with nothing gliding or crossfading.
    bool isSettled() const
    {
        // Retargeting a glide to its current delay leaves the first stage moving.
        // Only crossfade mode can ignore that state when deciding to skip next().
        return ! fading && now == target
               && (mode == DelayTimeMode::crossfade || (glide.value() == now && glide.isSettled()));
    }

    // Channel channel's output this sample from line, read before the sample is written: the read at delay(), or the
    // crossfade of the read at fadingFrom() into it.
    float read (const DelayLine& line, int channel, Interpolation interpolation) const
    {
        const float newRead = line.read (channel, now, interpolation);
        if (! fading)
            return newRead;
        const float oldRead = line.read (channel, from, interpolation);
        return static_cast<float> ((1.0 - shareNow) * oldRead + shareNow * static_cast<double> (newRead));
    }

private:
    Smoother glide, share;
    DelayTimeMode mode = DelayTimeMode::glide;
    double target = 1.0, now = 1.0, from = 1.0, shareNow = 1.0;
    bool fading = false;
};

} // namespace plugkit
