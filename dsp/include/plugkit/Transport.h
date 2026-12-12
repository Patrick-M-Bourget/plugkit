#pragma once

// New in plugkit, for a delay, an LFO or a tremolo that locks to the host's beat; no eq1 or comp1 piece reads the
// host's play head.
//
// The host's tempo and transport for one block, as plain C++: the Plugin Shell fills it from JUCE's play head once a
// block (plugkit/ui/HostTransport.h) and hands it to the Engine with its Settings. Each field is empty when the host
// doesn't give it; tempo() falls back to 120 BPM when the host gives no tempo, and usesFallbackTempo() says so.

#include <cstdint>
#include <optional>

namespace plugkit
{

// The tempo a synced time uses when the host gives none (a standalone app, or a host that is stopped and silent about
// its tempo), the default tempo of every major host.
inline constexpr double fallbackBpm = 120.0;

// A time signature: numerator beats of a 1/denominator note to a bar (4/4, 6/8).
struct TimeSignature
{
    int numerator = 4;
    int denominator = 4;

    bool operator== (const TimeSignature&) const = default;
};

// The host's loop, in quarter notes from the start of the session.
struct LoopRange
{
    double startPpq = 0.0;
    double endPpq = 0.0;

    bool operator== (const LoopRange&) const = default;
};

// The host's transport at the start of a block. Every position is at the block's first sample. A beat position is in
// quarter notes (PPQ) from the start of the session, whatever the time signature.
struct Transport
{
    std::optional<double> bpm;                    // the host's tempo, in quarter notes a minute
    std::optional<double> ppqPosition;            // the beat position of the block's first sample
    std::optional<double> ppqBarStart;            // the beat position where the current bar started
    std::optional<TimeSignature> timeSignature;   // the current bar's
    std::optional<std::int64_t> timeInSamples;    // the block's first sample, from the start of the session
    std::optional<bool> playing;                  // the transport is running (or recording)
    std::optional<bool> looping;                  // the host's loop is on
    std::optional<LoopRange> loop;                // where the loop is, on or off

    // The tempo to sync to: the host's, or fallbackBpm when it gives none or gives one that isn't positive.
    double tempo() const { return hasTempo() ? *bpm : fallbackBpm; }
    // Whether tempo() is the fallback, because the host gave no usable tempo.
    bool usesFallbackTempo() const { return ! hasTempo(); }
    // A quarter note's length at tempo(), in seconds.
    double secondsPerQuarterNote() const { return 60.0 / tempo(); }
    // Whether the transport is running; false when the host doesn't say.
    bool isPlaying() const { return playing.value_or (false); }

    bool operator== (const Transport&) const = default;

private:
    bool hasTempo() const { return bpm.has_value() && *bpm > 0.0; }
};

} // namespace plugkit
