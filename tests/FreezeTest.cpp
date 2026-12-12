// Freeze: its two shares fade and settle exactly, a loop under it takes no new input and holds what it has bit for
// bit, release makes no click, Global Bypass fades the input and keeps Freeze held, and the shares are delay1's own
// glides sample for sample.

#include "plugkit/DelayLine.h"
#include "plugkit/Freeze.h"
#include "plugkit/Smoother.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <vector>

using namespace plugkit;

namespace
{
// Samples until both shares are settled, at most limit.
int samplesToSettle (Freeze& freeze, int limit)
{
    int n = 0;
    while (! freeze.isSettled() && n < limit)
    {
        freeze.next();
        ++n;
    }
    return n;
}
} // namespace

TEST_CASE ("Freeze's shares fade to 0 and 1 and settle on them exactly, and fade back on release")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    CAPTURE (sampleRate);
    Freeze freeze;
    freeze.prepare (sampleRate);
    CHECK (freeze.shares().input == 1.0);
    CHECK (freeze.shares().hold == 0.0);
    CHECK (freeze.isSettled());

    const int limit = static_cast<int> (0.15 * sampleRate);
    freeze.setFrozen (true);
    // A fade, not a jump: a time constant in, each share has moved part of the way.
    for (int n = 0; n < static_cast<int> (glideTimeConstantSeconds * sampleRate); ++n)
        freeze.next();
    CHECK (freeze.shares().input > 0.1);
    CHECK (freeze.shares().input < 0.9);
    CHECK (freeze.shares().hold > 0.1);
    CHECK (freeze.shares().hold < 0.9);
    CHECK (samplesToSettle (freeze, limit) < limit);
    CHECK (freeze.shares().input == 0.0);
    CHECK (freeze.shares().hold == 1.0);

    freeze.setFrozen (false);
    CHECK (samplesToSettle (freeze, limit) > static_cast<int> (0.05 * sampleRate));
    CHECK (freeze.isSettled());
    CHECK (freeze.shares().input == 1.0);
    CHECK (freeze.shares().hold == 0.0);
}

TEST_CASE ("Under Freeze a loop takes no new input and repeats what it holds bit for bit")
{
    constexpr double sampleRate = 48000.0;
    constexpr int delay = 4800;
    Freeze freeze;
    freeze.prepare (sampleRate);
    DelayLine line;
    line.prepare (1, delay);

    const auto input = test::noise (1, 4 * 48000, 7)[0];
    std::vector<float> echoes (input.size());
    constexpr double feedback = 0.4;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        if (i == 48000)
            freeze.setFrozen (true);
        const auto share = freeze.next();
        const float echo = line.read (0, delay, Interpolation::linear);
        // As delay1's loop: the echo at Feedback, or at 100% as it is while frozen, between the two while fading.
        const double staged = feedback * echo;
        const double back = share.hold == 0.0 ? staged : share.hold == 1.0 ? echo : (1.0 - share.hold) * staged + share.hold * echo;
        line.write (0, static_cast<float> ((share.input == 0.0 ? 0.0 : share.input * input[i]) + back));
        line.advance();
        echoes[i] = echo;
    }

    // From a second after Freeze came on (its fade long settled), the loop holds: each echo is the one a delay before,
    // and the noise that went on coming in is nowhere in it.
    CHECK (test::samplePeak ({ echoes }) > 0.1);
    for (std::size_t i = 2 * 48000; i < echoes.size(); ++i)
        REQUIRE (echoes[i] == echoes[i - delay]);
}

TEST_CASE ("Freeze's shares fade in and out with no click")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    CAPTURE (sampleRate);
    constexpr double frequency = 1000.0;
    const int length = static_cast<int> (sampleRate);
    const auto tone = test::sine (frequency, 0.0, sampleRate, length);
    Freeze freeze;
    freeze.prepare (sampleRate);

    // The input into the loop at the input share, and the held loop at the hold share: Freeze on at a quarter, off at
    // a half, so each fades out and back in.
    test::Channels shared { std::vector<float> (tone.size()), std::vector<float> (tone.size()) };
    for (int i = 0; i < length; ++i)
    {
        if (i == length / 4)
            freeze.setFrozen (true);
        if (i == length / 2)
            freeze.setFrozen (false);
        const auto share = freeze.next();
        const auto at = static_cast<std::size_t> (i);
        shared[0][at] = static_cast<float> (share.input * tone[at]);
        shared[1][at] = static_cast<float> (share.hold * tone[at]);
    }
    CHECK (test::discontinuity (shared, frequency, sampleRate) < test::clickLimit);
}

TEST_CASE ("Global Bypass fades the input share and leaves Freeze held")
{
    constexpr double sampleRate = 48000.0;
    constexpr int limit = 48000;
    Freeze freeze;
    freeze.prepare (sampleRate);

    SECTION ("Bypassed alone: the input fades out, nothing is held")
    {
        freeze.setBypassed (true);
        for (int n = 0; n < limit && ! freeze.isSettled(); ++n)
            REQUIRE (freeze.next().hold == 0.0);
        CHECK (freeze.isSettled());
        CHECK (freeze.shares().input == 0.0);

        freeze.setBypassed (false);
        samplesToSettle (freeze, limit);
        CHECK (freeze.shares().input == 1.0);
    }

    SECTION ("Frozen, then bypassed: the hold stays whole and the input stays out")
    {
        freeze.setFrozen (true);
        samplesToSettle (freeze, limit);
        freeze.setBypassed (true);
        for (int n = 0; n < limit; ++n)
        {
            const auto share = freeze.next();
            REQUIRE (share.hold == 1.0);
            REQUIRE (share.input == 0.0);
        }

        // Released under bypass: the hold fades, and the input stays out until bypass goes.
        freeze.setFrozen (false);
        for (int n = 0; n < limit; ++n)
            REQUIRE (freeze.next().input == 0.0);
        CHECK (freeze.shares().hold == 0.0);
        freeze.setBypassed (false);
        samplesToSettle (freeze, limit);
        CHECK (freeze.shares().input == 1.0);
    }

    SECTION ("snap() jumps both shares to the settings")
    {
        freeze.setFrozen (true);
        freeze.setBypassed (true);
        freeze.snap();
        CHECK (freeze.isSettled());
        CHECK (freeze.shares().input == 0.0);
        CHECK (freeze.shares().hold == 1.0);
        CHECK (freeze.isFrozen());
        CHECK (freeze.isBypassed());
    }
}

TEST_CASE ("Freeze's shares are delay1's two glides, sample for sample")
{
    // delay1's Engine at 923bc0d: inputShare and freezeShare, each at plugkit's glide time constant, arrived within a
    // millionth; prepare() jumps them to the settings, and each change of settings sets their targets.
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);
    Smoother inputShare, freezeShare;
    const auto apply = [&] (bool frozen, bool bypassed, bool snap) {
        const double in = frozen || bypassed ? 0.0 : 1.0, hold = frozen ? 1.0 : 0.0;
        if (snap)
        {
            inputShare.reset (in);
            freezeShare.reset (hold);
        }
        else
        {
            inputShare.setTarget (in);
            freezeShare.setTarget (hold);
        }
    };

    // Settings change every so often, sometimes mid-fade, in every combination, starting frozen.
    struct Change
    {
        int at;
        bool frozen, bypassed;
    };
    const std::vector<Change> changes { { 0, true, false },     { 100, false, false }, { 400, true, true },
                                        { 5000, false, true },  { 5003, true, false }, { 9000, false, false },
                                        { 15000, true, false }, { 15500, true, true }, { 20000, false, false } };

    Freeze freeze;
    freeze.setFrozen (true);
    freeze.prepare (sampleRate);
    for (auto* smoother : { &inputShare, &freezeShare })
        smoother->configure (glideTimeConstantSeconds * sampleRate, 1.0e-6);
    apply (true, false, true);

    std::size_t next = 1;
    for (int i = 0; i < 30000; ++i)
    {
        if (next < changes.size() && changes[next].at == i)
        {
            freeze.setFrozen (changes[next].frozen);
            freeze.setBypassed (changes[next].bypassed);
            apply (changes[next].frozen, changes[next].bypassed, false);
            ++next;
        }
        const auto share = freeze.next();
        const double in = inputShare.next();
        const double hold = freezeShare.next();
        REQUIRE (share.input == in);
        REQUIRE (share.hold == hold);
    }
}

TEST_CASE ("Freeze allocates nothing once prepared")
{
    Freeze freeze;
    freeze.prepare (48000.0);
    test::AllocationGuard guard;
    freeze.setFrozen (true);
    freeze.setBypassed (true);
    double sum = 0.0;
    for (int n = 0; n < 10000; ++n)
    {
        const auto share = freeze.next();
        sum += share.input + share.hold;
    }
    freeze.setFrozen (false);
    freeze.snap();
    CHECK (guard.allocations() == 0);
    CHECK (sum > 0.0);
}
