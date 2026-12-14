// The Tap Set (plugkit#277): taps read from a Delay Line at a fraction of the main delay, each at its level and pan,
// gliding when they change so nothing clicks, fading out when turned off, held to what the line can read, the patterns
// the Pattern menu sets, and nothing allocated once prepared.

#include "plugkit/DelayLine.h"
#include "plugkit/TapSet.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace plugkit;

namespace
{

constexpr double rate = 48000.0;

struct Played
{
    std::vector<float> left, right;
};

// Plays samples of input through a line of length 1000 (channels 1 or 2, the same input on each, the right scaled by
// rightScale), the taps reading it at mainDelay before each sample is written; before (i) runs before sample i.
template <typename Before>
Played play (TapSet& taps, int channels, const std::vector<float>& input, double mainDelay, Before&& before, float rightScale = 1.0f)
{
    DelayLine line;
    line.prepare (channels, 1000);
    Played out;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        before (static_cast<int> (i));
        float left = 0.0f, right = 0.0f;
        taps.addTo (line, mainDelay, left, right);
        out.left.push_back (left);
        out.right.push_back (right);
        line.write (0, input[i]);
        if (channels > 1)
            line.write (1, input[i] * rightScale);
        line.advance();
    }
    return out;
}

Played play (TapSet& taps, int channels, const std::vector<float>& input, double mainDelay, float rightScale = 1.0f)
{
    return play (taps, channels, input, mainDelay, [] (int) {}, rightScale);
}

std::vector<float> impulse (int length)
{
    std::vector<float> x (static_cast<std::size_t> (length), 0.0f);
    x[0] = 1.0f;
    return x;
}

} // namespace

TEST_CASE ("Tap Set: a tap plays the input at its fraction of the main delay, at its level")
{
    TapSet taps;
    taps.setCount (2);
    taps.setTap (0, 0.5, 1.0, 0.0);
    taps.setTap (1, 0.25, 0.5, 0.0);
    taps.prepare (rate);
    const auto out = play (taps, 2, impulse (200), 100.0);
    // Main delay 100: the first tap at 50 samples, the second at 25, half as loud; nothing else.
    for (std::size_t i = 0; i < out.left.size(); ++i)
    {
        CAPTURE (i);
        const float expected = i == 50 ? 1.0f : i == 25 ? 0.5f : 0.0f;
        CHECK_THAT (out.left[i], WithinAbs (expected, 1.0e-6));
        CHECK_THAT (out.right[i], WithinAbs (expected, 1.0e-6));
    }
}

TEST_CASE ("Tap Set: pan is a balance on a stereo line and constant power on a mono one")
{
    TapSet taps;
    taps.setCount (1);
    taps.setTap (0, 0.5, 1.0, -1.0);
    taps.prepare (rate);
    // Hard left on stereo: the left as it is, the right silent.
    auto out = play (taps, 2, impulse (100), 100.0, 0.5f);
    CHECK_THAT (out.left[50], WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (out.right[50], WithinAbs (0.0, 1.0e-6));
    // Halfway right: the right as it is (0.5 of the input on that channel), the left at half.
    taps.setTap (0, 0.5, 1.0, 0.5);
    taps.reset();
    out = play (taps, 2, impulse (100), 100.0, 0.5f);
    CHECK_THAT (out.left[50], WithinAbs (0.5, 1.0e-6));
    CHECK_THAT (out.right[50], WithinAbs (0.5, 1.0e-6));
    // Centred on a mono line: both at -3 dB.
    taps.setTap (0, 0.5, 1.0, 0.0);
    taps.reset();
    out = play (taps, 1, impulse (100), 100.0);
    CHECK_THAT (out.left[50], WithinAbs (std::sqrt (0.5), 1.0e-6));
    CHECK_THAT (out.right[50], WithinAbs (std::sqrt (0.5), 1.0e-6));
}

TEST_CASE ("Tap Set: a change while playing glides, and a tap turned off fades out, so nothing clicks")
{
    TapSet taps;
    taps.setCount (1);
    taps.setTap (0, 0.5, 1.0, 0.0);
    taps.prepare (rate);
    // A steady input of 1: the tap plays 1 until its level is set to 0 at sample 3000, then glides down (settled within 6000 samples).
    const std::vector<float> ones (9000, 1.0f);
    auto out = play (taps, 2, ones, 100.0, [&] (int i) {
        if (i == 3000)
            taps.setTap (0, 0.5, 0.0, 0.0);
    });
    CHECK_THAT (out.left[2999], WithinAbs (1.0, 1.0e-6));
    CHECK (out.left[3000] > 0.99f);
    float biggestStep = 0.0f;
    for (std::size_t i = 3000; i < out.left.size(); ++i)
        biggestStep = std::max (biggestStep, std::abs (out.left[i] - out.left[i - 1]));
    CHECK (biggestStep < 0.01f);
    CHECK_THAT (out.left.back(), WithinAbs (0.0, 1.0e-5));

    // Turned off by the count: the same fade.
    taps.setTap (0, 0.5, 1.0, 0.0);
    taps.reset();
    out = play (taps, 2, ones, 100.0, [&] (int i) {
        if (i == 3000)
            taps.setCount (0);
    });
    CHECK (out.left[3000] > 0.99f);
    CHECK_THAT (out.left.back(), WithinAbs (0.0, 1.0e-5));
    CHECK (taps.getCount() == 0);
}

TEST_CASE ("Tap Set: a tap's read is held to what the line can read")
{
    TapSet taps;
    taps.setCount (2);
    taps.setTap (0, 0.0, 1.0, 0.0); // at 0: the shortest read Hermite takes before writing
    taps.setTap (1, 1.0, 1.0, 0.0); // at the whole main delay of 5000: past the line's 1000
    taps.prepare (rate);
    const auto out = play (taps, 2, impulse (1100), 5000.0);
    const auto shortest = static_cast<std::size_t> (shortestDelay (TapSet::interpolation) + 1.0);
    CHECK_THAT (out.left[shortest], WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (out.left[1000], WithinAbs (1.0, 1.0e-6));
    // Settings out of range are held to it.
    taps.setTap (0, 2.0, 3.0, -5.0);
    CHECK (taps.tap (0) == Tap { 1.0, 1.0, -1.0 });
}

TEST_CASE ("Tap Set: the patterns place count taps evenly, as a ramp, or at random from a seed")
{
    const auto even = tapPattern (TapPattern::even, 3);
    CHECK (even[0] == Tap { 0.25, 1.0, 0.0 });
    CHECK (even[1] == Tap { 0.5, 1.0, 0.0 });
    CHECK (even[2] == Tap { 0.75, 1.0, 0.0 });
    CHECK (even[3] == Tap {});

    const auto ramp = tapPattern (TapPattern::ramp, 3);
    CHECK (ramp[0].level < ramp[1].level);
    CHECK (ramp[1].level < ramp[2].level);
    CHECK_THAT (ramp[2].level, WithinAbs (0.75, 1.0e-12));

    const auto random = tapPattern (TapPattern::random, 8, 42);
    CHECK (random == tapPattern (TapPattern::random, 8, 42));
    CHECK_FALSE (random == tapPattern (TapPattern::random, 8, 43));
    for (int i = 0; i < 8; ++i)
    {
        const auto& tap = random[static_cast<std::size_t> (i)];
        CHECK (tap.fraction >= 0.05);
        CHECK (tap.fraction <= 0.95);
        CHECK (tap.level >= 0.4);
        CHECK (tap.level <= 1.0);
        CHECK (std::abs (tap.pan) <= 0.8);
        if (i > 0)
            CHECK (random[static_cast<std::size_t> (i - 1)].fraction <= tap.fraction);
    }
    CHECK (tapPattern (TapPattern::even, 20)[7].fraction < 1.0);
}

TEST_CASE ("Tap Set: nothing allocates once prepared")
{
    DelayLine line;
    line.prepare (2, 1000);
    TapSet taps;
    taps.prepare (rate);
    test::AllocationGuard guard;
    taps.setCount (maxTaps);
    for (int i = 0; i < maxTaps; ++i)
        taps.setTap (i, tapPattern (TapPattern::random, maxTaps)[static_cast<std::size_t> (i)]);
    float left = 0.0f, right = 0.0f;
    for (int i = 0; i < 2000; ++i)
    {
        taps.addTo (line, 800.0, left, right);
        line.write (0, 0.5f);
        line.write (1, -0.5f);
        line.advance();
    }
    CHECK (guard.allocations() == 0);
}
