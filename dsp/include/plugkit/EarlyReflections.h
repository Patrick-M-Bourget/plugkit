#pragma once

// New in plugkit: early reflections, the first echoes of a space off its nearest walls, as a stereo pattern of
// reflections read from a Delay Line, one pattern for each kind of space, at a size and a level.
//
// A pattern is a short fixed table of reflections, each a time in ms, a gain and a side (left or right). Built in:
// - Room: strong and close together, ten reflections within 40 ms.
// - Chamber: medium and even, eleven within 60 ms.
// - Hall: wide and late, eleven from 17 ms to under 100 ms, the sides apart.
// - None: no reflections, silence (a plate has none).
// Size scales every time, from 50% to 200%; the gains stay. Level scales the whole output, gliding to each new value.
//
// The input is stereo; its Mid ((left + right) / 2) goes into the line, and each reflection reads it back at its time,
// rounded to a whole sample, and plays at its gain on its own side. The output is the reflections alone, a wet
// signal: a caller mixes it with the tail and the dry signal. A new pattern or size crossfades from the old pattern
// to the new through plugkit's Crossfade, so a switch makes no click; one set while a crossfade runs waits for it to
// finish, then crossfades on from there.
//
// A blend (setBlend) plays a second pattern beside the first, for a space between two kinds (reverb1's stepless
// Space): weight 0 is the first alone, exactly as with no blend, 1 the second alone, and between them both at
// equal-power gains (the first's scaled by the square root of 1 - weight, the second's by the square root of weight),
// so the reflections' energy holds across a sweep. A new weight crossfades like a new pattern, so a sweep makes no
// click.
//
// placedReflections (pattern, size) gives where a pattern's reflections land, in seconds, and their gains, for a
// display to draw, on any thread. It allocates only in prepare().

#include "plugkit/AudioBlock.h"
#include "plugkit/Crossfade.h"
#include "plugkit/DelayLine.h"
#include "plugkit/Smoother.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <span>

namespace plugkit
{

// In this order, which never changes, so a choice parameter can store the index.
enum class ReflectionPattern
{
    Room,
    Chamber,
    Hall,
    None
};

enum class ReflectionSide
{
    Left,
    Right
};

// One reflection of a pattern, at 100% size.
struct Reflection
{
    double ms = 0.0;
    double gain = 0.0;
    ReflectionSide side = ReflectionSide::Left;
};

namespace reflections
{
inline constexpr auto L = ReflectionSide::Left;
inline constexpr auto R = ReflectionSide::Right;

// Strong and close together, falling quickly.
inline constexpr std::array<Reflection, 10> room { { { 3.1, 0.84, L },
                                                     { 4.7, 0.80, R },
                                                     { 7.3, 0.72, R },
                                                     { 9.9, 0.69, L },
                                                     { 13.6, 0.61, L },
                                                     { 16.2, 0.57, R },
                                                     { 21.4, 0.49, R },
                                                     { 25.9, 0.44, L },
                                                     { 31.7, 0.37, L },
                                                     { 37.3, 0.31, R } } };

// Medium, about 5 ms apart, falling evenly.
inline constexpr std::array<Reflection, 11> chamber { { { 5.3, 0.58, L },
                                                        { 10.6, 0.55, R },
                                                        { 15.4, 0.52, R },
                                                        { 20.9, 0.48, L },
                                                        { 26.2, 0.45, L },
                                                        { 31.0, 0.42, R },
                                                        { 36.7, 0.39, R },
                                                        { 41.8, 0.36, L },
                                                        { 47.3, 0.33, L },
                                                        { 52.5, 0.30, R },
                                                        { 57.9, 0.27, L } } };

// Late and spread wide, the first after 17 ms.
inline constexpr std::array<Reflection, 11> hall { { { 17.2, 0.52, L },
                                                     { 21.9, 0.48, R },
                                                     { 29.4, 0.45, R },
                                                     { 35.8, 0.42, L },
                                                     { 44.1, 0.38, L },
                                                     { 51.7, 0.35, R },
                                                     { 60.3, 0.32, R },
                                                     { 68.8, 0.29, L },
                                                     { 77.5, 0.26, L },
                                                     { 86.9, 0.23, R },
                                                     { 96.4, 0.20, L } } };
} // namespace reflections

// A pattern's reflections at 100% size, in time order; None's is empty.
constexpr std::span<const Reflection> reflectionsOf (ReflectionPattern pattern)
{
    switch (pattern)
    {
        case ReflectionPattern::Room: return reflections::room;
        case ReflectionPattern::Chamber: return reflections::chamber;
        case ReflectionPattern::Hall: return reflections::hall;
        case ReflectionPattern::None: return {};
    }
    return {};
}

inline constexpr double smallestReflectionSize = 0.5, largestReflectionSize = 2.0;
// The most reflections a pattern has.
inline constexpr std::size_t maxReflections = 12;
// The most reflections a blend of two patterns has.
inline constexpr std::size_t maxBlendedReflections = 2 * maxReflections;
// The latest any reflection lands, in seconds: the latest of any pattern at the largest size.
inline constexpr double latestReflectionSeconds = 0.1 * largestReflectionSize;

static_assert (reflections::room.size() <= maxReflections && reflections::chamber.size() <= maxReflections
               && reflections::hall.size() <= maxReflections);
static_assert (reflections::room.back().ms <= 100.0 && reflections::chamber.back().ms <= 100.0 && reflections::hall.back().ms <= 100.0);

// One reflection where it lands at a size: its time in seconds, its gain and its side.
struct PlacedReflection
{
    double seconds = 0.0;
    double gain = 0.0;
    ReflectionSide side = ReflectionSide::Left;
};

// A pattern's reflections placed at a size, in time order; a blend's, the first pattern's then the second's.
struct PlacedReflections
{
    std::array<PlacedReflection, maxBlendedReflections> items {};
    std::size_t count = 0;

    std::span<const PlacedReflection> span() const { return { items.data(), count }; }
    auto begin() const { return items.begin(); }
    auto end() const { return items.begin() + static_cast<std::ptrdiff_t> (count); }
};

// Where pattern's reflections land at size (50% to 200%, 1 is 100%), in seconds, and their gains, before Level: for
// a display to draw. Any thread.
inline PlacedReflections placedReflections (ReflectionPattern pattern, double size)
{
    size = std::clamp (size, smallestReflectionSize, largestReflectionSize);
    PlacedReflections placed;
    for (const auto& reflection : reflectionsOf (pattern))
        placed.items[placed.count++] = { reflection.ms * size / 1000.0, reflection.gain, reflection.side };
    return placed;
}

// Where a blend's reflections land at size, and their gains before Level: pattern's then toward's, at their
// equal-power gains for weight (0 is pattern alone, 1 toward alone), leaving out a side whose gain is 0. Any thread.
inline PlacedReflections placedReflections (ReflectionPattern pattern, double size, ReflectionPattern toward, double weight)
{
    weight = std::clamp (weight, 0.0, 1.0);
    size = std::clamp (size, smallestReflectionSize, largestReflectionSize);
    PlacedReflections placed;
    const auto add = [&placed, size] (ReflectionPattern which, double scale) {
        if (scale <= 0.0)
            return;
        for (const auto& reflection : reflectionsOf (which))
            placed.items[placed.count++] = { reflection.ms * size / 1000.0, reflection.gain * scale, reflection.side };
    };
    add (pattern, weight == 0.0 ? 1.0 : std::sqrt (1.0 - weight));
    add (toward, weight == 1.0 ? 1.0 : std::sqrt (weight));
    return placed;
}

class EarlyReflections
{
public:
    // Allocates the line for the latest reflection at sampleRate, and clears it. The pattern, size and level jump to
    // their settings.
    void prepare (double newSampleRate)
    {
        assert (newSampleRate > 0.0);
        sampleRate = newSampleRate;
        line.prepare (1, delaySamplesFor (latestReflectionSeconds, sampleRate) + 1);
        share.configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
        level.configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
        snap();
    }

    // The kind of space, crossfading to it: None until set.
    void setPattern (ReflectionPattern pattern) { wanted.pattern = pattern; }
    ReflectionPattern getPattern() const { return wanted.pattern; }

    // Size, from 0.5 (50%) to 2 (200%), crossfading to it.
    void setSize (double size) { wanted.size = std::clamp (size, smallestReflectionSize, largestReflectionSize); }
    double getSize() const { return wanted.size; }

    // A second pattern blended in at weight, 0 (the pattern set alone, the default) to 1 (toward alone), crossfading
    // to it.
    void setBlend (ReflectionPattern toward, double weight)
    {
        wanted.toward = toward;
        wanted.weight = std::clamp (weight, 0.0, 1.0);
    }
    ReflectionPattern getBlendPattern() const { return wanted.toward; }
    double getBlendWeight() const { return wanted.weight; }

    // Level, as a gain on the whole output (1 is the pattern's own gains), gliding to it.
    void setLevel (double gain)
    {
        levelTarget = std::max (gain, 0.0);
        level.setTarget (levelTarget);
    }
    double getLevel() const { return levelTarget; }

    // The pattern, size and level set, at once, with no crossfade or glide.
    void snap()
    {
        current = layOut (wanted);
        fading = false;
        share.reset (0.0);
        level.reset (levelTarget);
    }

    // Empties the line. Safe on the audio thread.
    void reset() { line.clear(); }

    // Where the reflections of the pattern, blend and size set land, in seconds, and their gains before Level.
    PlacedReflections reflections() const { return placedReflections (wanted.pattern, wanted.size, wanted.toward, wanted.weight); }

    // Replaces block's stereo input with its early reflections, in place. Block holds 2 channels.
    void process (AudioBlock block)
    {
        assert (block.numChannels == 2);
        for (int start = 0; start < block.numSamples; start += chunkSamples)
        {
            const int count = std::min (chunkSamples, block.numSamples - start);
            float* channels[] = { block.channels[0] + start, block.channels[1] + start };
            processChunk ({ channels, 2, count });
        }
    }

private:
    static constexpr int chunkSamples = 64;

    struct Setting
    {
        ReflectionPattern pattern = ReflectionPattern::None;
        double size = 1.0;
        ReflectionPattern toward = ReflectionPattern::None;
        double weight = 0.0;

        bool operator== (const Setting&) const = default;
    };

    // A pattern at a size, as delays in whole samples.
    struct Layout
    {
        Setting setting;
        std::array<int, maxBlendedReflections> delay {};
        std::array<double, maxBlendedReflections> gain {};
        std::array<int, maxBlendedReflections> channel {};
        std::size_t count = 0;
    };

    Layout layOut (const Setting& setting) const
    {
        Layout layout;
        layout.setting = setting;
        for (const auto& reflection : placedReflections (setting.pattern, setting.size, setting.toward, setting.weight))
        {
            // Read before writing, 1 is the sample written last: no reflection lands sooner.
            layout.delay[layout.count] = std::max (1, static_cast<int> (std::lround (reflection.seconds * sampleRate)));
            layout.gain[layout.count] = reflection.gain;
            layout.channel[layout.count] = reflection.side == ReflectionSide::Left ? 0 : 1;
            ++layout.count;
        }
        return layout;
    }

    // Each side's sum of layout's reflections, read before this sample is written.
    void read (const Layout& layout, double (&out)[2]) const
    {
        out[0] = out[1] = 0.0;
        for (std::size_t r = 0; r < layout.count; ++r)
            out[layout.channel[r]] += layout.gain[r] * static_cast<double> (line.read (0, layout.delay[r], Interpolation::linear));
    }

    void processChunk (AudioBlock piece)
    {
        // A change waits for a crossfade under way, then crossfades on from the pattern it reached.
        if (! fading && ! (wanted == current.setting))
        {
            next = layOut (wanted);
            share.reset (0.0);
            share.setTarget (1.0);
            fading = true;
        }

        for (int i = 0; i < piece.numSamples; ++i)
        {
            const double mid = 0.5 * (static_cast<double> (piece.channels[0][i]) + static_cast<double> (piece.channels[1][i]));
            double out[2];
            read (current, out);
            if (fading)
            {
                double incoming[2];
                read (next, incoming);
                nextOut[0][static_cast<std::size_t> (i)] = static_cast<float> (incoming[0]);
                nextOut[1][static_cast<std::size_t> (i)] = static_cast<float> (incoming[1]);
            }
            line.write (0, static_cast<float> (mid));
            line.advance();
            piece.channels[0][i] = static_cast<float> (out[0]);
            piece.channels[1][i] = static_cast<float> (out[1]);
        }

        if (fading)
        {
            const float* incoming[] = { nextOut[0].data(), nextOut[1].data() };
            crossfade (share, piece, ConstAudioBlock { incoming, 2, piece.numSamples });
            if (share.isSettled() && share.value() == 1.0)
            {
                current = next;
                share.reset (0.0);
                fading = false;
            }
        }

        if (level.isSettled() && level.value() == 1.0)
            return;
        for (int i = 0; i < piece.numSamples; ++i)
        {
            const double gain = level.next();
            for (int ch = 0; ch < 2; ++ch)
                piece.channels[ch][i] = static_cast<float> (gain * piece.channels[ch][i]);
        }
    }

    double sampleRate = 48000.0;
    DelayLine line; // the input's Mid
    Setting wanted;
    Layout current, next;
    bool fading = false;
    Smoother share; // next's share of the output while fading
    Smoother level;
    double levelTarget = 1.0;
    std::array<std::array<float, chunkSamples>, 2> nextOut {};
};

} // namespace plugkit
