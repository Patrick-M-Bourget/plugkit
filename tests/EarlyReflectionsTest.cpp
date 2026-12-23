// Early reflections: an impulse comes back as the pattern's reflections, at their times rounded to a sample and their
// gains, scaled by Size, at every sample rate checked; the built-in patterns are the spaces they name; None is
// silence; a switch of pattern or size, or a new Level, makes no click; a blend at weight 0 or 1 plays its one pattern
// bit for bit, and a sweep of the weight makes no click; any cut of blocks gives the same output; and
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

TEST_CASE ("A blend at weight 0 plays the first pattern bit for bit, at 1 the second, and between them both at equal power")
{
    constexpr double sampleRate = 48000.0;
    auto impulse = [] {
        test::Channels audio { std::vector<float> (12000), std::vector<float> (12000) };
        audio[0][0] = audio[1][0] = 1.0f;
        return audio;
    };
    for (const auto first : patterns)
        for (const auto second : patterns)
        {
            CAPTURE (static_cast<int> (first), static_cast<int> (second));
            auto plain = preparedFor (first, 1.3, sampleRate), other = preparedFor (second, 1.3, sampleRate);
            auto atZero = preparedFor (first, 1.3, sampleRate), atOne = preparedFor (first, 1.3, sampleRate);
            atZero.setBlend (second, 0.0);
            atOne.setBlend (second, 1.0);
            atZero.snap();
            atOne.snap();
            auto a = impulse(), b = impulse(), c = impulse(), d = impulse();
            play (plain, a);
            play (atZero, b);
            play (other, c);
            play (atOne, d);
            CHECK (a == b);
            CHECK (c == d);
        }

    // Half way between Room and Hall: each reflection of both, at its gain times the square root of a half.
    auto half = preparedFor (ReflectionPattern::Room, 1.0, sampleRate);
    half.setBlend (ReflectionPattern::Hall, 0.5);
    half.snap();
    const auto placed = half.reflections();
    REQUIRE (placed.count == reflections::room.size() + reflections::hall.size());
    CHECK (std::abs (placed.items[0].gain - reflections::room[0].gain * std::sqrt (0.5)) < 1.0e-12);
    CHECK (std::abs (placed.items[reflections::room.size()].gain - reflections::hall[0].gain * std::sqrt (0.5)) < 1.0e-12);
    auto audio = impulse();
    play (half, audio);
    const auto at = [&] (double ms) { return static_cast<std::size_t> (std::lround (ms * sampleRate / 1000.0)); };
    const auto& r = reflections::room[0];
    CHECK (std::abs (audio[r.side == ReflectionSide::Left ? 0 : 1][at (r.ms)] - r.gain * std::sqrt (0.5)) < 1.0e-6);
}

TEST_CASE ("Sweeping a blend from Room through Chamber and Hall to None over 2 s makes no click")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    CAPTURE (sampleRate);
    constexpr double frequency = 500.0;
    const int length = static_cast<int> (2.6 * sampleRate);
    auto reflections = preparedFor (ReflectionPattern::Room, 1.0, sampleRate);
    const auto tone = test::sine (frequency, -6.0, sampleRate, length);
    test::Channels audio { tone, tone };
    // A space from 0 (Room) to 3 (None), moved a block at a time from 0.3 s to 2.3 s, as a host's automation does.
    constexpr std::array order { ReflectionPattern::Room, ReflectionPattern::Chamber, ReflectionPattern::Hall, ReflectionPattern::None };
    std::vector<float*> pointers (2);
    const int block = 64;
    for (int start = 0; start < length; start += block)
    {
        const double space = std::clamp ((start / sampleRate - 0.3) / 2.0, 0.0, 1.0) * 3.0;
        const auto lower = static_cast<std::size_t> (std::min (std::floor (space), 2.0));
        reflections.setPattern (order[lower]);
        reflections.setBlend (order[lower + 1], space - static_cast<double> (lower));
        const int count = std::min (block, length - start);
        pointers = { audio[0].data() + start, audio[1].data() + start };
        reflections.process ({ pointers.data(), 2, count });
    }
    CHECK (test::discontinuity (audio, frequency, sampleRate, static_cast<std::size_t> (0.2 * sampleRate)) < test::clickLimit);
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

TEST_CASE ("A blend's placed reflections leave out a side at weight 0 or 1, hold weight and size to their ranges, and list the first pattern's then the second's")
{
    // Weight 0 leaves out the second pattern entirely: room's ten, exactly as a plain Room at the same size.
    {
        const auto placed = placedReflections (ReflectionPattern::Room, 1.0, ReflectionPattern::Hall, 0.0);
        REQUIRE (placed.count == reflections::room.size());
        for (std::size_t r = 0; r < reflections::room.size(); ++r)
        {
            CHECK (placed.items[r].seconds == reflections::room[r].ms * 1.0 / 1000.0);
            CHECK (placed.items[r].gain == reflections::room[r].gain);
            CHECK (placed.items[r].side == reflections::room[r].side);
        }
    }
    // Weight 1 leaves out the first pattern: hall's eleven, exactly as a plain Hall at the same size.
    {
        const auto placed = placedReflections (ReflectionPattern::Room, 1.0, ReflectionPattern::Hall, 1.0);
        REQUIRE (placed.count == reflections::hall.size());
        for (std::size_t r = 0; r < reflections::hall.size(); ++r)
        {
            CHECK (placed.items[r].seconds == reflections::hall[r].ms * 1.0 / 1000.0);
            CHECK (placed.items[r].gain == reflections::hall[r].gain);
            CHECK (placed.items[r].side == reflections::hall[r].side);
        }
    }
    // A weight outside 0 to 1 holds to the nearer end, with the same gains and counts as that end.
    {
        const auto low = placedReflections (ReflectionPattern::Room, 1.0, ReflectionPattern::Hall, -0.5);
        REQUIRE (low.count == reflections::room.size());
        CHECK (low.items[0].gain == reflections::room[0].gain);
        const auto high = placedReflections (ReflectionPattern::Room, 1.0, ReflectionPattern::Hall, 1.5);
        REQUIRE (high.count == reflections::hall.size());
        CHECK (high.items[0].gain == reflections::hall[0].gain);
    }
    // Between the ends, the first pattern at sqrt (1 - weight) then the second at sqrt (weight), in that order.
    {
        const auto placed = placedReflections (ReflectionPattern::Room, 1.0, ReflectionPattern::Hall, 0.25);
        REQUIRE (placed.count == reflections::room.size() + reflections::hall.size());
        CHECK (placed.items[0].gain == reflections::room[0].gain * std::sqrt (0.75));
        CHECK (placed.items[reflections::room.size()].gain == reflections::hall[0].gain * 0.5);
        CHECK (placed.items[reflections::room.size()].seconds == reflections::hall[0].ms / 1000.0);
        CHECK (placed.items[reflections::room.size()].side == ReflectionSide::Left);
        CHECK (placed.items[reflections::room.size() - 1].seconds > placed.items[reflections::room.size()].seconds);
    }
    // Size holds to 0.5..2, the second pattern's reflections at the size as well.
    {
        const auto big = placedReflections (ReflectionPattern::Room, 3.0, ReflectionPattern::Hall, 0.5);
        CHECK (big.items[reflections::room.size()].seconds == reflections::hall[0].ms * 2.0 / 1000.0);
        const auto small = placedReflections (ReflectionPattern::Room, 0.1, ReflectionPattern::Hall, 0.5);
        CHECK (small.items[reflections::room.size()].seconds == reflections::hall[0].ms * 0.5 / 1000.0);
    }
    // None on one side leaves only the other side's reflections; None on both places none.
    {
        const auto first = placedReflections (ReflectionPattern::None, 1.0, ReflectionPattern::Hall, 0.5);
        REQUIRE (first.count == reflections::hall.size());
        CHECK (first.items[0].gain == reflections::hall[0].gain * std::sqrt (0.5));
        const auto second = placedReflections (ReflectionPattern::Hall, 1.0, ReflectionPattern::None, 0.5);
        REQUIRE (second.count == reflections::hall.size());
        CHECK (second.items[0].gain == reflections::hall[0].gain * std::sqrt (0.5));
        const auto same = placedReflections (ReflectionPattern::Chamber, 1.0, ReflectionPattern::Chamber, 0.5);
        CHECK (same.count == 2 * reflections::chamber.size());
        const auto none = placedReflections (ReflectionPattern::None, 1.0, ReflectionPattern::None, 0.7);
        CHECK (none.count == 0);
    }
}

TEST_CASE ("Early reflections hold a blend's weight to 0 to 1 and read out the blend set")
{
    // A fresh reflections reads the default blend: no second pattern at weight 0.
    EarlyReflections fresh;
    CHECK (fresh.getBlendPattern() == ReflectionPattern::None);
    CHECK (fresh.getBlendWeight() == 0.0);

    auto reflections = preparedFor (ReflectionPattern::Room, 2.0, 48000.0);
    reflections.setBlend (ReflectionPattern::Hall, 2.0);
    CHECK (reflections.getBlendWeight() == 1.0);
    CHECK (reflections.reflections().count == reflections::hall.size());

    reflections.setBlend (ReflectionPattern::Hall, -1.0);
    CHECK (reflections.getBlendWeight() == 0.0);
    CHECK (reflections.reflections().count == reflections::room.size());

    reflections.setBlend (ReflectionPattern::Hall, 0.25);
    CHECK (reflections.getBlendPattern() == ReflectionPattern::Hall);
    const auto placed = reflections.reflections();
    const auto expected = placedReflections (ReflectionPattern::Room, 2.0, ReflectionPattern::Hall, 0.25);
    REQUIRE (placed.count == expected.count);
    for (std::size_t i = 0; i < placed.count; ++i)
    {
        CHECK (placed.items[i].seconds == expected.items[i].seconds);
        CHECK (placed.items[i].gain == expected.items[i].gain);
        CHECK (placed.items[i].side == expected.items[i].side);
    }
}
