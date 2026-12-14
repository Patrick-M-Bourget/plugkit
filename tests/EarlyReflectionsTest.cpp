// Early reflections: an impulse comes back as the pattern's reflections, at their times rounded to a sample and their
// gains, scaled by Size, at every sample rate checked; the built-in patterns are the spaces they name; None is
// silence; a switch of pattern or size, or a new Level, makes no click; any cut of blocks gives the same output; and
// nothing allocates.

#include "plugkit/EarlyReflections.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace plugkit;

namespace
{
constexpr std::array patterns { ReflectionPattern::Room, ReflectionPattern::Chamber, ReflectionPattern::Hall };

// Runs audio through reflections in place, in blocks of 512.
void play (EarlyReflections& reflections, test::Channels& audio)
{
    test::processInBlocks ([&] (float* const* channels, int numChannels, int numSamples) {
        reflections.process ({ channels, numChannels, numSamples });
    }, audio);
}

EarlyReflections preparedFor (ReflectionPattern pattern, double size, double sampleRate)
{
    EarlyReflections reflections;
    reflections.setPattern (pattern);
    reflections.setSize (size);
    reflections.prepare (sampleRate);
    return reflections;
}
} // namespace

TEST_CASE ("An impulse comes back as the pattern's reflections, at their times and gains, scaled by Size")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const auto pattern = GENERATE (from_range (patterns));
    const double size = GENERATE (0.5, 1.0, 1.37, 2.0);
    CAPTURE (sampleRate, static_cast<int> (pattern), size);

    auto reflections = preparedFor (pattern, size, sampleRate);
    const int length = static_cast<int> (0.25 * sampleRate);
    test::Channels audio { test::impulse (length), test::impulse (length) };
    play (reflections, audio);

    // Each reflection from the pattern's table, its time scaled by Size and rounded to a sample, on its own side.
    test::Channels expected { std::vector<float> (audio[0].size()), std::vector<float> (audio[1].size()) };
    for (const auto& reflection : reflectionsOf (pattern))
    {
        const auto at = static_cast<std::size_t> (std::lround (reflection.ms * size / 1000.0 * sampleRate));
        expected[reflection.side == ReflectionSide::Left ? 0 : 1][at] += static_cast<float> (reflection.gain);
    }
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < expected[ch].size(); ++i)
        {
            CAPTURE (ch, i);
            REQUIRE (audio[ch][i] == expected[ch][i]);
        }
}

TEST_CASE ("The built-in patterns are the spaces they name")
{
    const auto room = reflectionsOf (ReflectionPattern::Room);
    const auto chamber = reflectionsOf (ReflectionPattern::Chamber);
    const auto hall = reflectionsOf (ReflectionPattern::Hall);
    CHECK (reflectionsOf (ReflectionPattern::None).empty());

    // Room: 8 to 12 strong reflections within 40 ms. Chamber: within 60 ms. Hall: the first at 15 to 20 ms, within
    // 100 ms.
    CHECK (room.size() >= 8);
    CHECK (room.size() <= 12);
    CHECK (room.back().ms <= 40.0);
    CHECK (chamber.back().ms <= 60.0);
    CHECK (chamber.back().ms > room.back().ms);
    CHECK (hall.front().ms >= 15.0);
    CHECK (hall.front().ms <= 20.0);
    CHECK (hall.back().ms <= 100.0);
    CHECK (hall.back().ms > chamber.back().ms);
    CHECK (room.front().gain > chamber.front().gain);
    CHECK (chamber.front().gain > hall.front().gain);

    for (const auto pattern : patterns)
    {
        const auto table = reflectionsOf (pattern);
        CAPTURE (static_cast<int> (pattern));
        int left = 0;
        for (std::size_t r = 0; r < table.size(); ++r)
        {
            // In time order, each later one no louder, all under 1.
            REQUIRE (table[r].gain > 0.0);
            REQUIRE (table[r].gain < 1.0);
            if (r > 0)
            {
                REQUIRE (table[r].ms > table[r - 1].ms);
                REQUIRE (table[r].gain <= table[r - 1].gain);
            }
            left += table[r].side == ReflectionSide::Left ? 1 : 0;
        }
        // Both sides hear about as many.
        CHECK (std::abs (2 * left - static_cast<int> (table.size())) <= 1);
    }
}

TEST_CASE ("The reflections read out where they land and their gains, for a display")
{
    EarlyReflections reflections;
    reflections.setPattern (ReflectionPattern::Hall);
    reflections.setSize (1.5);
    reflections.prepare (48000.0);
    const auto placed = reflections.reflections();
    const auto table = reflectionsOf (ReflectionPattern::Hall);
    REQUIRE (placed.count == table.size());
    for (std::size_t r = 0; r < table.size(); ++r)
    {
        CHECK (placed.span()[r].seconds == table[r].ms * 1.5 / 1000.0);
        CHECK (placed.span()[r].gain == table[r].gain);
        CHECK (placed.span()[r].side == table[r].side);
    }
    // Size holds to its range; None places nothing.
    CHECK (placedReflections (ReflectionPattern::Room, 5.0).span().back().seconds == reflections::room.back().ms * 2.0 / 1000.0);
    CHECK (placedReflections (ReflectionPattern::Room, 0.1).span().front().seconds == reflections::room.front().ms * 0.5 / 1000.0);
    CHECK (placedReflections (ReflectionPattern::None, 1.0).count == 0);
}

TEST_CASE ("None returns silence")
{
    auto reflections = preparedFor (ReflectionPattern::None, 1.0, 48000.0);
    auto audio = test::noise (2, 48000, 5);
    play (reflections, audio);
    CHECK (test::samplePeak (audio) == 0.0);
}

// An impulse on one side alone reads as the Mid of the input, half of the sum,
// so both reflections come back at half the table's gain.
TEST_CASE ("Early reflections take the Mid of the input, and reset empties the line")
{
    const auto table = reflectionsOf (ReflectionPattern::Room);
    const auto first = static_cast<std::size_t> (std::lround (table.front().ms / 1000.0 * 48000.0));
    const auto second = static_cast<std::size_t> (std::lround (table[1].ms / 1000.0 * 48000.0));
    const auto leftGain = static_cast<float> (table.front().gain * 0.5);
    const auto rightGain = static_cast<float> (table[1].gain * 0.5);

    // An impulse on the left only: both reflections read the Mid, which is half the unit impulse.
    {
        auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
        test::Channels audio { test::impulse (4800), std::vector<float> (4800) };
        play (reflections, audio);
        CHECK (audio[0][first] == leftGain);
        CHECK (audio[1][second] == rightGain);
    }
    // The same with the impulse on the right only, in a fresh line.
    {
        auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
        test::Channels audio { std::vector<float> (4800), test::impulse (4800) };
        play (reflections, audio);
        CHECK (audio[0][first] == leftGain);
        CHECK (audio[1][second] == rightGain);
    }
    // An impulse on both channels, then reset: the line is empty, so silence follows.
    {
        auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
        test::Channels played { test::impulse (100), test::impulse (100) };
        play (reflections, played);
        CHECK (test::samplePeak (played) == 0.0);
        reflections.reset();
        test::Channels silence { std::vector<float> (4800), std::vector<float> (4800) };
        play (reflections, silence);
        CHECK (test::samplePeak (silence) == 0.0);
    }
}

// Size out of range is held to 0.5..2, and a negative Level to 0, so the reflections fall silent.
TEST_CASE ("Early reflections hold Size and Level to their ranges")
{
    {
        auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
        reflections.setSize (5.0);
        CHECK (reflections.getSize() == 2.0);
        reflections.setSize (0.1);
        CHECK (reflections.getSize() == 0.5);
    }
    {
        auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
        reflections.setLevel (-0.5);
        CHECK (reflections.getLevel() == 0.0);
        reflections.snap();
        test::Channels audio { test::impulse (4800), test::impulse (4800) };
        play (reflections, audio);
        CHECK (test::samplePeak (audio) == 0.0);
    }
}

TEST_CASE ("Level scales the reflections, gliding to a new value")
{
    auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 48000.0);
    reflections.setLevel (0.5);
    reflections.snap();
    const int length = 4800;
    test::Channels audio { test::impulse (length), test::impulse (length) };
    play (reflections, audio);
    const auto first = static_cast<std::size_t> (std::lround (reflectionsOf (ReflectionPattern::Room).front().ms / 1000.0 * 48000.0));
    CHECK (audio[0][first] == static_cast<float> (0.5 * static_cast<float> (reflectionsOf (ReflectionPattern::Room).front().gain)));
}

TEST_CASE ("Switching the pattern or the size, or a new Level, makes no click")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    CAPTURE (sampleRate);
    constexpr double frequency = 500.0;
    const int length = static_cast<int> (1.6 * sampleRate);
    auto reflections = preparedFor (ReflectionPattern::Room, 1.0, sampleRate);
    const auto tone = test::sine (frequency, -6.0, sampleRate, length);
    test::Channels audio { tone, tone };

    // A change every 0.2 s, once every reflection has arrived (the onset of a reflection is a step of its own), and one
    // during a crossfade, which waits for it.
    std::vector<float*> pointers (2);
    const int block = 64;
    for (int start = 0; start < length; start += block)
    {
        const double seconds = start / sampleRate;
        if (seconds >= 0.4 && seconds < 0.4 + block / sampleRate)
            reflections.setPattern (ReflectionPattern::Hall);
        if (seconds >= 0.41 && seconds < 0.41 + block / sampleRate)
            reflections.setSize (0.6);
        if (seconds >= 0.8 && seconds < 0.8 + block / sampleRate)
            reflections.setPattern (ReflectionPattern::Chamber);
        if (seconds >= 1.0 && seconds < 1.0 + block / sampleRate)
            reflections.setLevel (0.3);
        if (seconds >= 1.2 && seconds < 1.2 + block / sampleRate)
            reflections.setPattern (ReflectionPattern::None);
        const int count = std::min (block, length - start);
        pointers = { audio[0].data() + start, audio[1].data() + start };
        reflections.process ({ pointers.data(), 2, count });
    }
    CHECK (reflections.getSize() == 0.6);
    const auto from = static_cast<std::size_t> (0.3 * sampleRate);
    CHECK (test::samplePeak ({ std::vector<float> (audio[0].begin() + static_cast<std::ptrdiff_t> (1.5 * sampleRate), audio[0].end()) }) == 0.0);
    CHECK (test::discontinuity (audio, frequency, sampleRate, from) < test::clickLimit);
}

TEST_CASE ("Early reflections come out the same however the audio is cut into blocks")
{
    auto reference = test::noise (2, 24000, 8);
    auto whole = preparedFor (ReflectionPattern::Chamber, 1.2, 48000.0);
    whole.process ({ std::vector<float*> { reference[0].data(), reference[1].data() }.data(), 2, 24000 });
    for (const auto& cuts : test::blockCuts())
    {
        auto audio = test::noise (2, 24000, 8);
        auto reflections = preparedFor (ReflectionPattern::Chamber, 1.2, 48000.0);
        test::processInBlocks ([&] (float* const* channels, int numChannels, int numSamples) {
            reflections.process ({ channels, numChannels, numSamples });
        }, audio, cuts);
        CHECK (audio == reference);
    }
}

TEST_CASE ("Early reflections allocate nothing once prepared")
{
    auto reflections = preparedFor (ReflectionPattern::Room, 1.0, 96000.0);
    auto audio = test::noise (2, 9600, 4);
    std::vector<float*> pointers { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    reflections.setPattern (ReflectionPattern::Hall);
    reflections.setSize (1.8);
    reflections.setLevel (0.7);
    reflections.process ({ pointers.data(), 2, 9600 });
    const auto placed = reflections.reflections();
    reflections.reset();
    CHECK (guard.allocations() == 0);
    CHECK (placed.count > 0);
}
