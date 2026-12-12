#pragma once

// New in plugkit, for a chorus, a flanger, a vibrato, a phaser, a tremolo, a delay's wow and flutter and a reverb's
// modulation; nothing in eq1 or comp1 modulates.
//
// The LFO: a low-frequency oscillator from -1 to 1, in one of seven shapes, at a rate in Hz or synced to a note value
// on the host's beat, with each channel's phase ahead of the one before by a set part of a cycle (the stereo spread).
// Every channel follows one phase, so the channels keep their spread however the rate moves.
//
// Read it once a sample (value(), then advance()) for a delay read, which must move smoothly; or once a run of
// plugkit::runSamples for a gain or a filter: set value() as a Smoother's target, step the Smoother each sample, and
// skip (runSamples). Call beginBlock() at each block's start with the host's transport.
//
// Synced, while the host plays, the phase is worked out from the beat position at each block's start: cycle k starts
// at beat k times the note's length in quarter notes, from the start of the session, so the LFO lands on the same phase
// at the same beat however the host splits its blocks, and starts each pass of a loop where it started the last.
// Stopped, or with no beat position, it runs on at the note's rate at the host's tempo. Free-running, it restarts at
// phase 0 when the transport starts, unless retrigger is off.
//
// The random shapes draw one value a cycle from a sequence fixed by the seed and the cycle's number, so a synced random
// LFO gives the same values at the same beats, and channels in phase give the same values.

#include "plugkit/NoteValue.h"
#include "plugkit/Transport.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace plugkit
{

// In this order, which never changes, so a choice parameter can store the index.
enum class LfoShape
{
    sine,          // sin (2 pi phase): 0 at phase 0, rising, 1 at a quarter
    triangle,      // 0 at phase 0, rising, 1 at a quarter, -1 at three quarters
    sawUp,         // -1 at phase 0 rising to 1, then a jump back
    sawDown,       // 1 at phase 0 falling to -1, then a jump back
    square,        // 1 for the first half, -1 for the second, each edge a half-cosine squareEdgeSeconds long, centred
                   // on phase 0 (rising) and a half (falling)
    sampleAndHold, // one random value a cycle, held
    smoothRandom   // one random value a cycle, reached at the cycle's start and glided to the next along a half-cosine
};

// A square's edge time when none is set: short enough to keep it square up to tens of Hz, long enough not to click.
inline constexpr double defaultSquareEdgeSeconds = 0.002;
// The usual stereo spread for a chorus: the second channel a quarter of a cycle (90 degrees) ahead of the first.
inline constexpr double defaultSpreadCycles = 0.25;

struct LfoSettings
{
    LfoShape shape = LfoShape::sine;
    double rateHz = 1.0;      // the rate while not synced
    bool synced = false;      // whether the rate is note, at the host's tempo
    NoteValue note {};        // one cycle a note, while synced
    double spreadCycles = defaultSpreadCycles; // how far each channel leads the one before, in cycles: 0 is in phase
    double squareEdgeSeconds = defaultSquareEdgeSeconds; // each square edge's length, up to half a cycle; 0 is hard
    bool retrigger = true;    // free-running, restart at phase 0 when the transport starts
    std::uint64_t seed = 0;   // which random sequence the random shapes draw from

    bool operator== (const LfoSettings&) const = default;
};

// The random shapes' value for cycle number cycle, from -1 up to (not including) 1, the same every time for the same
// seed and cycle (a SplitMix64 hash).
inline double lfoRandom (std::uint64_t seed, std::int64_t cycle)
{
    std::uint64_t z = seed * 0x9E3779B97F4A7C15ull + static_cast<std::uint64_t> (cycle) + 0x632BE59BD9B4E019ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return static_cast<double> (z >> 11) * 0x1.0p-52 - 1.0;
}

// A shape's value at phase (0 up to 1) of cycle number cycle, with a square's edges edgeCycles long (0 to a half).
inline double lfoValue (LfoShape shape, double phase, std::int64_t cycle, double edgeCycles, std::uint64_t seed)
{
    switch (shape)
    {
        case LfoShape::sine: return std::sin (2.0 * std::numbers::pi * phase);
        case LfoShape::triangle:
            if (phase < 0.25)
                return 4.0 * phase;
            if (phase < 0.75)
                return 2.0 - 4.0 * phase;
            return 4.0 * phase - 4.0;
        case LfoShape::sawUp: return 2.0 * phase - 1.0;
        case LfoShape::sawDown: return 1.0 - 2.0 * phase;
        case LfoShape::square:
        {
            const double half = 0.5 * edgeCycles;
            if (phase < half)
                return -std::cos (std::numbers::pi * (phase + half) / edgeCycles);
            if (phase > 1.0 - half)
                return -std::cos (std::numbers::pi * (phase - (1.0 - half)) / edgeCycles);
            if (phase > 0.5 - half && phase < 0.5 + half)
                return std::cos (std::numbers::pi * (phase - (0.5 - half)) / edgeCycles);
            return phase < 0.5 ? 1.0 : -1.0;
        }
        case LfoShape::sampleAndHold: return lfoRandom (seed, cycle);
        case LfoShape::smoothRandom:
        {
            const double from = lfoRandom (seed, cycle), to = lfoRandom (seed, cycle + 1);
            return from + (to - from) * 0.5 * (1.0 - std::cos (std::numbers::pi * phase));
        }
    }
    return 0.0;
}

class Lfo
{
public:
    static constexpr int maxChannels = 8;

    // Before the first block, and whenever the sample rate or the channel count changes. Restarts at phase 0.
    void prepare (double newSampleRate, int newNumChannels)
    {
        assert (newSampleRate > 0.0 && newNumChannels >= 1 && newNumChannels <= maxChannels);
        sampleRate = newSampleRate;
        numChannels = std::clamp (newNumChannels, 1, maxChannels);
        wasPlaying = false;
        reset();
    }

    // The settings from the next sample on. The phase carries on from where it is, so a rate change doesn't jump.
    void setSettings (const LfoSettings& newSettings)
    {
        current = newSettings;
        updateRate();
    }
    const LfoSettings& settings() const { return current; }

    // Back to phase 0 of cycle 0.
    void reset()
    {
        phaseNow = 0.0;
        cycleNow = 0;
    }

    // At each block's start, before its first sample: takes the host's tempo, sets a synced phase from the beat
    // position while the host plays, and restarts a free-running LFO as the transport starts (with retrigger on).
    void beginBlock (const Transport& transport)
    {
        tempo = transport.tempo();
        updateRate();
        const bool playing = transport.isPlaying();
        if (current.synced && playing && transport.ppqPosition)
        {
            const double cycles = *transport.ppqPosition / quarterNotes (current.note);
            const double whole = std::floor (cycles);
            cycleNow = static_cast<std::int64_t> (whole);
            phaseNow = cycles - whole;
        }
        else if (! current.synced && current.retrigger && playing && ! wasPlaying)
            reset();
        wasPlaying = playing;
    }

    // Channel channel's value at this sample, -1 to 1.
    double value (int channel) const
    {
        const double phase = phaseNow + current.spreadCycles * channel;
        const double whole = std::floor (phase);
        return lfoValue (current.shape, phase - whole, cycleNow + static_cast<std::int64_t> (whole), edgeCycles, current.seed);
    }

    // On to the next sample.
    void advance() { moveBy (increment); }
    // On by samples at once: a run, for an LFO read once a run.
    void skip (int samples) { moveBy (increment * samples); }

    // The rate now, in Hz: rateHz, or the note's rate at the host's tempo while synced.
    double rate() const { return rateNow; }
    // The first channel's phase now, 0 up to 1, and the number of its cycle.
    double phase() const { return phaseNow; }
    std::int64_t cycle() const { return cycleNow; }
    int getNumChannels() const { return numChannels; }

private:
    void updateRate()
    {
        rateNow = current.synced ? noteHz (current.note, tempo) : std::max (current.rateHz, 0.0);
        increment = rateNow / sampleRate;
        edgeCycles = std::clamp (current.squareEdgeSeconds * rateNow, 0.0, 0.5);
    }

    void moveBy (double cycles)
    {
        phaseNow += cycles;
        if (phaseNow >= 1.0)
        {
            const double whole = std::floor (phaseNow);
            cycleNow += static_cast<std::int64_t> (whole);
            phaseNow -= whole;
        }
    }

    LfoSettings current;
    double sampleRate = 48000.0, tempo = fallbackBpm;
    double rateNow = 1.0, increment = 1.0 / 48000.0, edgeCycles = 0.0;
    double phaseNow = 0.0;
    std::int64_t cycleNow = 0;
    int numChannels = 1;
    bool wasPlaying = false;
};

} // namespace plugkit
