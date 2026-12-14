#pragma once

// New in plugkit, for delay1's Tap Lane (plugkit#277, from delay1's study of FabFilter Timeless 3): extra taps between a
// delay's main echoes, read from the same DelayLine, so one delay plays a rhythmic pattern. A later multi-tap plugin
// uses the same pieces.
//
// Up to maxTaps taps, each a read of a DelayLine at a fraction of the main delay (its Time), with a level and a pan.
// Each tap's fraction, level and pan glide to where they are set (Smoother, glideTimeConstantSeconds), so a change
// while playing never clicks, and a tap turned off (past setCount) fades out rather than stopping. The taps read the
// line before it is written (DelayLine::read), as a feedback delay's loop does, and add their sound to the sample's
// output: the plugin decides whether the taps feed back (delay1's don't; they are heard once a pass).
//
// Pan is a balance on a stereo line: centred, a tap plays both channels as they are; towards one side the other side
// turns down, to silence at the end. On a one-channel line both outputs get the tap, panned at constant power.
//
// It allocates nothing: every tap's state is fixed-size, so prepare(), set...() and addTo() are safe on the audio
// thread once the line is prepared.
//
//   taps.prepare (sampleRate);
//   taps.setCount (count);
//   taps.setTap (i, fraction, level, pan);         // each block, from the host parameters
//   for each sample:
//       float left = 0, right = 0;
//       taps.addTo (line, mainDelaySamples, left, right);
//       ... the main echo, the line's write and advance() ...
//
// The patterns (tapPattern) are plain functions, so the plugin's Pattern menu sets every tap's parameters from the same
// values the tests check.

#include "plugkit/DelayLine.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace plugkit
{

inline constexpr int maxTaps = 8;

// A tap's settings: where it reads, as a fraction of the main delay (0 to 1); its level, as a gain (0 to 1); and its
// pan, -1 (left) to 1 (right).
struct Tap
{
    double fraction = 0.5, level = 1.0, pan = 0.0;

    bool operator== (const Tap&) const = default;
};

// The Pattern menu's patterns: Even spaces the taps evenly between two echoes at full level; Ramp spaces them evenly,
// each louder than the one before, up to the echo; Random places, levels and pans them from a seed, the same seed
// giving the same pattern.
enum class TapPattern
{
    even,
    ramp,
    random
};

// count taps in pattern (the rest at their defaults), left to right.
inline std::array<Tap, maxTaps> tapPattern (TapPattern pattern, int count, std::uint32_t seed = 1)
{
    std::array<Tap, maxTaps> taps {};
    count = std::clamp (count, 0, maxTaps);
    const auto evenAt = [count] (int i) { return static_cast<double> (i + 1) / static_cast<double> (count + 1); };
    if (pattern != TapPattern::random)
    {
        for (int i = 0; i < count; ++i)
            taps[static_cast<std::size_t> (i)] = { evenAt (i),
                                                   pattern == TapPattern::even ? 1.0 : static_cast<double> (i + 1) / static_cast<double> (count + 1), 0.0 };
        return taps;
    }
    // A small linear congruential generator, so the pattern is the same on every platform.
    std::uint32_t state = seed == 0 ? 1u : seed;
    const auto next = [&state] {
        state = state * 1664525u + 1013904223u;
        return static_cast<double> (state >> 8) / static_cast<double> (1u << 24);
    };
    for (int i = 0; i < count; ++i)
    {
        auto& tap = taps[static_cast<std::size_t> (i)];
        tap.fraction = 0.05 + 0.9 * next();
        tap.level = 0.4 + 0.6 * next();
        tap.pan = -0.8 + 1.6 * next();
    }
    std::sort (taps.begin(), taps.begin() + count, [] (const Tap& a, const Tap& b) { return a.fraction < b.fraction; });
    return taps;
}

class TapSet
{
public:
    // How each tap reads between samples: Hermite, smooth as its fraction glides.
    static constexpr Interpolation interpolation = Interpolation::hermite;

    void prepare (double sampleRate)
    {
        const double timeConstant = glideTimeConstantSeconds * sampleRate;
        for (auto& tap : glides)
            for (auto* smoother : { &tap.fraction, &tap.level, &tap.pan })
                smoother->configure (timeConstant, 1.0e-6);
        reset();
    }

    // Every tap straight to where it is set, with no glide: on a reset of the plugin, or before the first block.
    void reset()
    {
        for (std::size_t i = 0; i < glides.size(); ++i)
        {
            glides[i].fraction.reset (settings[i].fraction);
            glides[i].level.reset (on (i) ? settings[i].level : 0.0);
            glides[i].pan.reset (settings[i].pan);
        }
    }

    // How many taps play, from the first: 0 to maxTaps. Those past it fade out.
    void setCount (int newCount)
    {
        count = std::clamp (newCount, 0, maxTaps);
        for (std::size_t i = 0; i < glides.size(); ++i)
            glides[i].level.setTarget (on (i) ? settings[i].level : 0.0);
    }

    int getCount() const { return count; }

    // Tap index's settings, held to their ranges; it glides there.
    void setTap (int index, double fraction, double level, double pan)
    {
        if (index < 0 || index >= maxTaps)
            return;
        const auto i = static_cast<std::size_t> (index);
        settings[i] = { std::clamp (fraction, 0.0, 1.0), std::clamp (level, 0.0, 1.0), std::clamp (pan, -1.0, 1.0) };
        glides[i].fraction.setTarget (settings[i].fraction);
        glides[i].level.setTarget (on (i) ? settings[i].level : 0.0);
        glides[i].pan.setTarget (settings[i].pan);
    }

    void setTap (int index, const Tap& tap) { setTap (index, tap.fraction, tap.level, tap.pan); }

    const Tap& tap (int index) const { return settings[static_cast<std::size_t> (std::clamp (index, 0, maxTaps - 1))]; }

    // The taps' sound for this sample, added to left and right: each tap reads line (before this sample is written) at
    // its fraction of mainDelaySamples, held to what the line can read. Moves every glide on by one sample, playing or
    // not, so call it once a sample.
    void addTo (const DelayLine& line, double mainDelaySamples, float& left, float& right)
    {
        const double shortest = shortestDelay (interpolation) + 1.0;
        const double longest = static_cast<double> (line.getLength());
        const bool stereo = line.getNumChannels() > 1;
        for (auto& tap : glides)
        {
            const double fraction = tap.fraction.next();
            const double level = tap.level.next();
            const double pan = tap.pan.next();
            if (level <= 0.0 || longest < shortest || line.getNumChannels() == 0)
                continue;
            const double delay = std::clamp (fraction * mainDelaySamples, shortest, longest);
            if (stereo)
            {
                const double leftGain = level * std::min (1.0, 1.0 - pan), rightGain = level * std::min (1.0, 1.0 + pan);
                left += static_cast<float> (leftGain * line.read (0, delay, interpolation));
                right += static_cast<float> (rightGain * line.read (1, delay, interpolation));
            }
            else
            {
                const double angle = (pan + 1.0) * std::numbers::pi / 4.0;
                const double sample = level * line.read (0, delay, interpolation);
                left += static_cast<float> (std::cos (angle) * sample);
                right += static_cast<float> (std::sin (angle) * sample);
            }
        }
    }

private:
    struct Glides
    {
        Smoother fraction, level, pan;
    };

    bool on (std::size_t index) const { return static_cast<int> (index) < count; }

    std::array<Tap, maxTaps> settings {};
    std::array<Glides, maxTaps> glides {};
    int count = 0;
};

} // namespace plugkit
