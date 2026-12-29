// Delay-time changes: Glide follows the Smoother's glide exactly and bends the pitch by as much and for as long as it
// says, with no click; Crossfade keeps each read at its own time, makes no pitch change and no click, and after the
// crossfade is a line set to the new time, exactly; a change during a crossfade waits for it; switching mode mid-change;
// jumpTo lands at once, mid-glide or mid-crossfade, and stays;
// a synced time through a tempo change at every block size; and no allocation.

#include "plugkit/DelayTime.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Modulation.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <vector>

using plugkit::DelayLine;
using plugkit::DelayTime;
using plugkit::DelayTimeMode;
using plugkit::Interpolation;

namespace
{

constexpr double pi = std::numbers::pi;
constexpr double tone = 440.0, level = 0.5;

double toneAt (double n, double sampleRate) { return level * std::sin (2.0 * pi * tone * n / sampleRate); }

// A delay through a DelayLine read with time: a sample at a time, the time's next() then a read before the write. Calls
// change (n) before sample n so a test can move the target; records the time read at each sample.
struct Rig
{
    double sampleRate;
    DelayTime time;
    DelayLine line;
    std::vector<float> out;
    std::vector<double> delays, fromDelays, shares;

    Rig (double rate, double startDelay, DelayTimeMode mode, double glideSeconds = plugkit::defaultDelayGlideSeconds)
        : sampleRate (rate)
    {
        time.prepare (sampleRate, startDelay, glideSeconds);
        time.setMode (mode);
        line.prepare (1, 1.0, sampleRate);
    }

    template <typename Change>
    void play (std::size_t n, Change&& change)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            change (i);
            time.next();
            const auto at = static_cast<double> (out.size());
            out.push_back (time.read (line, 0, Interpolation::hermite));
            delays.push_back (time.delay());
            fromDelays.push_back (time.isCrossfading() ? time.fadingFrom() : time.delay());
            shares.push_back (time.newShare());
            line.write (0, static_cast<float> (toneAt (at, sampleRate)));
            line.advance();
        }
    }
    void play (std::size_t n)
    {
        play (n, [] (std::size_t) {});
    }
};

// The tone as it was delay samples before sample n, read before n is written.
double ideal (std::size_t n, double delay, double sampleRate) { return toneAt (static_cast<double> (n) - delay, sampleRate); }

// The largest step a sample of the tone takes.
double toneStep (double sampleRate) { return level * 2.0 * pi * tone / sampleRate; }

} // namespace

TEST_CASE ("Delay time, retargeting a moving glide to its current delay does not settle it", "[delaytime]")
{
    DelayTime time;
    time.prepare (48000.0, 1000.0);
    time.setTarget (2000.0);
    time.next();
    const double here = time.delay();
    time.setTarget (here);
    CHECK_FALSE (time.isSettled());
    time.next();
    CHECK (time.delay() > here);
}

TEST_CASE ("Delay time, Glide: the time follows the Smoother's glide and the repeats bend by as much and as long as it says", "[delaytime]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double glideSeconds = GENERATE (0.05, 0.1);
    const double from = 0.1 * sampleRate, to = 0.2 * sampleRate;
    Rig rig (sampleRate, from, DelayTimeMode::glide, glideSeconds);
    const auto changeAt = static_cast<std::size_t> (0.25 * sampleRate);
    // The glide lands on the target, within the Smoother's millionth of a sample, about 25 time constants on.
    const auto n = changeAt + static_cast<std::size_t> (30.0 * glideSeconds * sampleRate);
    rig.play (n, [&] (std::size_t i) {
        if (i == changeAt)
            rig.time.setTarget (to);
    });

    // The Smoother's glide, sample for sample.
    plugkit::Smoother reference;
    reference.configure (glideSeconds * sampleRate, 1.0e-6);
    reference.reset (from);
    reference.setTarget (to);
    for (std::size_t i = changeAt; i < n; ++i)
        REQUIRE (rig.delays[i] == reference.next());
    CHECK (rig.delays.back() == to);
    CHECK (rig.time.isSettled());

    // Each output sample is the tone the gliding time earlier: no click on top of the bend.
    double worst = 0.0;
    for (std::size_t i = static_cast<std::size_t> (to) + 2; i < n; ++i)
        worst = std::max (worst, std::abs (rig.out[i] - ideal (i, rig.delays[i], sampleRate)));
    CHECK (worst < 2.0e-4);

    // The bend: the pitch drops by the glide's fastest rate, a time constant in, and is back within 15 of them.
    double fastest = 0.0;
    std::size_t fastestAt = changeAt;
    for (std::size_t i = changeAt + 1; i < n; ++i)
        if (rig.delays[i] - rig.delays[i - 1] > fastest)
        {
            fastest = rig.delays[i] - rig.delays[i - 1];
            fastestAt = i;
        }
    CHECK (std::abs (static_cast<double> (fastestAt - changeAt) - glideSeconds * sampleRate) <= 2.0);
    const std::vector<float> heard (rig.out.begin() + static_cast<long> (changeAt - static_cast<std::size_t> (0.05 * sampleRate)), rig.out.end());
    const auto track = plugkit::test::voiced (plugkit::test::pitchTrack (heard, sampleRate, { 100.0, 1000.0, 0.001 }));
    // The bottom of the bend, looked for over its first three time constants.
    std::vector<plugkit::test::Reading> bend;
    std::ranges::copy_if (track, std::back_inserter (bend), [glideSeconds] (const auto& r) { return r.seconds > 0.05 && r.seconds < 0.05 + 3.0 * glideSeconds; });
    REQUIRE (! bend.empty());
    const auto lowest = std::ranges::min_element (bend, {}, &plugkit::test::Reading::value);
    // A frame averages the pitch over its few milliseconds around the bend's bottom, which reads it a little shallow:
    // within 1 % of the bend's size (hundreds of cents, over two octaves for the faster glide).
    const double bendCents = plugkit::test::cents (tone * (1.0 - fastest), tone);
    CHECK (bendCents < -700.0);
    CHECK (std::abs (plugkit::test::cents (lowest->value, tone * (1.0 - fastest))) < 0.01 * std::abs (bendCents));
    CHECK (std::abs (lowest->seconds - 0.05 - glideSeconds) < 0.25 * glideSeconds);
    for (const auto& reading : track)
        if (reading.seconds > 0.05 + 15.0 * glideSeconds && reading.seconds < static_cast<double> (heard.size()) / sampleRate - 0.05)
            REQUIRE (std::abs (plugkit::test::cents (reading.value, tone)) < 1.0);
}

TEST_CASE ("Delay time, Crossfade: each read keeps its time, the jump is clean, and afterwards it is the new time exactly", "[delaytime]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const double from = 0.1 * sampleRate + 0.37, to = 0.23 * sampleRate + 0.81;
    Rig rig (sampleRate, from, DelayTimeMode::crossfade);
    const auto changeAt = static_cast<std::size_t> (0.25 * sampleRate);
    const auto n = changeAt + static_cast<std::size_t> (0.3 * sampleRate);
    rig.play (n, [&] (std::size_t i) {
        if (i == changeAt)
            rig.time.setTarget (to);
    });

    // A line set to the new time from the start.
    Rig fixed (sampleRate, to, DelayTimeMode::crossfade);
    fixed.play (n);

    // plugkit's Crossfade share, from the old read to the new.
    plugkit::Smoother share;
    share.configure (plugkit::glideTimeConstantSeconds * sampleRate, 1.0e-6);
    share.reset (0.0);
    share.setTarget (1.0);
    std::size_t settledAt = n;
    for (std::size_t i = changeAt; i < n; ++i)
    {
        REQUIRE (rig.delays[i] == to);
        if (settledAt == n)
        {
            const double s = share.next();
            REQUIRE (rig.shares[i] == s);
            if (share.isSettled())
                settledAt = i; // the new read alone from here
            else
                REQUIRE (rig.fromDelays[i] == from);
        }
    }
    // It is heard as done in about 50 ms, and lands on exactly 1 within a millionth, about 20 time constants on.
    REQUIRE (settledAt < changeAt + static_cast<std::size_t> (0.2 * sampleRate));
    for (std::size_t i = settledAt; i < n; ++i)
        REQUIRE (rig.out[i] == fixed.out[i]);
    CHECK (rig.time.isSettled());

    // No click: no step larger than the tone's own and the share's step across the two reads.
    double largestShareStep = 0.0;
    for (std::size_t i = changeAt + 1; i < n; ++i)
        largestShareStep = std::max (largestShareStep, rig.shares[i] - rig.shares[i - 1]);
    for (std::size_t i = static_cast<std::size_t> (to) + 2; i < n; ++i)
        REQUIRE (std::abs (rig.out[i] - rig.out[i - 1]) <= toneStep (sampleRate) + 2.0 * level * largestShareStep + 1.0e-5);
}

TEST_CASE ("Delay time, Crossfade: a jump makes no pitch change", "[delaytime]")
{
    // A jump of whole periods of the tone, so the two reads are in phase and only a pitch change could show.
    const double sampleRate = 48000.0, period = sampleRate / tone;
    const double from = 2000.0, to = from + 37.0 * period;
    Rig rig (sampleRate, from, DelayTimeMode::crossfade);
    const auto changeAt = static_cast<std::size_t> (0.3 * sampleRate);
    rig.play (static_cast<std::size_t> (0.8 * sampleRate), [&] (std::size_t i) {
        if (i == changeAt)
            rig.time.setTarget (to);
    });
    const std::vector<float> heard (rig.out.begin() + static_cast<long> (to) + 10, rig.out.end());
    for (const auto& reading : plugkit::test::voiced (plugkit::test::pitchTrack (heard, sampleRate, { 150.0, 1000.0, 0.002 })))
        REQUIRE (std::abs (plugkit::test::cents (reading.value, tone)) < 0.1);

    // Glide over the same jump bends it.
    Rig glide (sampleRate, from, DelayTimeMode::glide);
    glide.play (static_cast<std::size_t> (0.8 * sampleRate), [&] (std::size_t i) {
        if (i == changeAt)
            glide.time.setTarget (to);
    });
    const std::vector<float> bent (glide.out.begin() + static_cast<long> (to) + 10, glide.out.end());
    double furthest = 0.0;
    for (const auto& reading : plugkit::test::voiced (plugkit::test::pitchTrack (bent, sampleRate, { 150.0, 1000.0, 0.002 })))
        furthest = std::max (furthest, std::abs (plugkit::test::cents (reading.value, tone)));
    CHECK (furthest > 100.0);
}

TEST_CASE ("Delay time, Crossfade: a change during a crossfade waits for it, then crossfades on to the latest", "[delaytime]")
{
    const double sampleRate = 48000.0;
    Rig rig (sampleRate, 1000.0, DelayTimeMode::crossfade);
    rig.play (static_cast<std::size_t> (0.4 * sampleRate), [&] (std::size_t i) {
        if (i == 100)
            rig.time.setTarget (3000.0);
        if (i == 400)
            rig.time.setTarget (5000.0);
        if (i == 600)
            rig.time.setTarget (7000.0);
    });
    // Two crossfades: 1000 to 3000, then, once it settles, 3000 to the latest, 7000. 5000 is never read.
    std::vector<std::pair<double, double>> fades;
    for (std::size_t i = 0; i < rig.delays.size(); ++i)
        if (rig.fromDelays[i] != rig.delays[i] && (fades.empty() || fades.back() != std::pair { rig.fromDelays[i], rig.delays[i] }))
            fades.emplace_back (rig.fromDelays[i], rig.delays[i]);
    CHECK (fades == std::vector<std::pair<double, double>> { { 1000.0, 3000.0 }, { 3000.0, 7000.0 } });
    CHECK (rig.delays.back() == 7000.0);
    CHECK (rig.time.isSettled());
}

TEST_CASE ("Delay time: switching mode partway through a change", "[delaytime]")
{
    const double sampleRate = 48000.0;
    SECTION ("Glide to Crossfade crossfades from where the glide stands")
    {
        Rig rig (sampleRate, 1000.0, DelayTimeMode::glide);
        rig.play (2000, [&] (std::size_t i) {
            if (i == 10)
                rig.time.setTarget (5000.0);
            if (i == 1000)
                rig.time.setMode (DelayTimeMode::crossfade);
        });
        const double stood = rig.delays[999];
        CHECK (stood > 1000.0);
        CHECK (stood < 5000.0);
        CHECK (rig.fromDelays[1000] == stood);
        CHECK (rig.delays[1000] == 5000.0);
    }
    SECTION ("Crossfade to Glide finishes the crossfade, then glides")
    {
        Rig rig (sampleRate, 1000.0, DelayTimeMode::crossfade);
        rig.play (static_cast<std::size_t> (3.5 * sampleRate), [&] (std::size_t i) {
            if (i == 10)
                rig.time.setTarget (5000.0);
            if (i == 100)
            {
                rig.time.setMode (DelayTimeMode::glide);
                rig.time.setTarget (6000.0);
            }
        });
        CHECK (rig.delays[100] == 5000.0);
        CHECK (rig.fromDelays[100] == 1000.0);
        std::size_t fadeEnds = 100;
        while (rig.fromDelays[fadeEnds] != rig.delays[fadeEnds])
            ++fadeEnds;
        CHECK (rig.delays[fadeEnds] == 5000.0);
        CHECK (rig.delays[fadeEnds + 1] > 5000.0);
        CHECK (rig.delays[fadeEnds + 1] < 5001.0);
        CHECK (rig.delays.back() == 6000.0);
    }
}

// A jump in the middle of a glide or a crossfade lands at once and stays there.
TEST_CASE ("Delay time: jumpTo lands at once, mid-glide or mid-crossfade", "[delaytime]")
{
    const double sampleRate = 48000.0;
    SECTION ("Mid-glide")
    {
        Rig rig (sampleRate, 1000.0, DelayTimeMode::glide);
        rig.play (8000, [&] (std::size_t i) {
            if (i == 10)
                rig.time.setTarget (5000.0);
            if (i == 200)
                rig.time.jumpTo (3000.0);
        });
        REQUIRE (rig.delays[199] > 1000.0);
        REQUIRE (rig.delays[199] < 5000.0);
        for (std::size_t i = 200; i < rig.delays.size(); ++i)
            REQUIRE (rig.delays[i] == 3000.0);
        CHECK (rig.time.isSettled());
        CHECK (rig.time.getTarget() == 3000.0);

        // A line set to the jump's time from the start, exactly.
        Rig fixed (sampleRate, 3000.0, DelayTimeMode::glide);
        fixed.play (8000);
        REQUIRE (fixed.out.back() != 0.0f);
        for (std::size_t i = 200; i < rig.out.size(); ++i)
            REQUIRE (rig.out[i] == fixed.out[i]);
    }
    SECTION ("Mid-crossfade")
    {
        Rig rig (sampleRate, 1000.0, DelayTimeMode::crossfade);
        rig.play (8000, [&] (std::size_t i) {
            if (i == 10)
                rig.time.setTarget (5000.0);
            if (i == 100)
            {
                REQUIRE (rig.time.isCrossfading());
                rig.time.jumpTo (3000.0);
                CHECK (! rig.time.isCrossfading());
                CHECK (rig.time.isSettled());
                CHECK (rig.time.delay() == 3000.0);
                CHECK (rig.time.newShare() == 1.0);
            }
        });
        for (std::size_t i = 100; i < rig.delays.size(); ++i)
        {
            REQUIRE (rig.delays[i] == 3000.0);
            REQUIRE (rig.fromDelays[i] == 3000.0);
            REQUIRE (rig.shares[i] == 1.0);
        }
        CHECK (rig.time.isSettled());

        // A line set to the jump's time from the start, exactly.
        Rig fixed (sampleRate, 3000.0, DelayTimeMode::crossfade);
        fixed.play (8000);
        REQUIRE (fixed.out.back() != 0.0f);
        for (std::size_t i = 100; i < rig.out.size(); ++i)
            REQUIRE (rig.out[i] == fixed.out[i]);
    }
}

TEST_CASE ("Delay time: a synced time follows a tempo change by the mode, at every block size", "[delaytime]")
{
    const double sampleRate = 48000.0;
    const plugkit::NoteValue note { plugkit::NoteLength::eighth, plugkit::NoteFeel::dotted };
    const DelayTimeMode mode = GENERATE (DelayTimeMode::glide, DelayTimeMode::crossfade);
    const int blockSize = GENERATE (1, 32, 512, 4096);

    // 120 BPM for half a second, ramping to 90 over two, then 90 for four seconds, long enough for a glide to land.
    const auto bpmAt = [sampleRate] (std::size_t i) {
        const double t = static_cast<double> (i) / sampleRate;
        return t < 0.5 ? 120.0 : (t < 2.5 ? 120.0 - 15.0 * (t - 0.5) : 90.0);
    };
    const auto n = static_cast<std::size_t> (6.5 * sampleRate);
    plugkit::Transport start;
    start.bpm = 120.0;
    Rig rig (sampleRate, plugkit::syncedDelaySamples (note, start, sampleRate), mode);
    rig.play (n, [&] (std::size_t i) {
        if (i % static_cast<std::size_t> (blockSize) == 0)
        {
            plugkit::Transport transport;
            transport.bpm = bpmAt (i);
            rig.time.setTarget (plugkit::syncedDelaySamples (note, transport, sampleRate));
            REQUIRE (rig.time.getTarget() == plugkit::noteSamples (note, bpmAt (i), sampleRate));
        }
    });

    // It lands on the new tempo's time.
    CHECK (rig.delays.back() == plugkit::noteSamples (note, 90.0, sampleRate));
    CHECK (rig.time.isSettled());

    // With no click on the way.
    const auto longest = static_cast<std::size_t> (std::ceil (plugkit::noteSamples (note, 90.0, sampleRate))) + 2;
    if (mode == DelayTimeMode::glide)
    {
        double worst = 0.0;
        for (std::size_t i = longest; i < n; ++i)
            worst = std::max (worst, std::abs (rig.out[i] - ideal (i, rig.delays[i], sampleRate)));
        CHECK (worst < 2.0e-4);
    }
    else
    {
        double largestShareStep = 0.0;
        for (std::size_t i = 1; i < n; ++i)
            largestShareStep = std::max (largestShareStep, std::abs (rig.shares[i] - rig.shares[i - 1]) * (rig.shares[i] < rig.shares[i - 1] ? 0.0 : 1.0));
        for (std::size_t i = longest; i < n; ++i)
            REQUIRE (std::abs (rig.out[i] - rig.out[i - 1]) <= toneStep (sampleRate) + 2.0 * level * largestShareStep + 1.0e-5);
        // And each read stays at its own time: the time read only ever jumps, never glides.
        for (std::size_t i = 1; i < n; ++i)
            if (rig.delays[i] != rig.delays[i - 1])
                REQUIRE (rig.fromDelays[i] == rig.delays[i - 1]);
    }
}

TEST_CASE ("Delay time: allocates nothing once prepared", "[delaytime]")
{
    DelayTime time;
    time.prepare (48000.0, 1000.0);
    DelayLine line;
    line.prepare (1, 1.0, 48000.0);
    plugkit::test::AllocationGuard guard;
    double sum = 0.0;
    for (int i = 0; i < 20000; ++i)
    {
        if (i % 1000 == 0)
        {
            time.setMode (i % 2000 == 0 ? DelayTimeMode::glide : DelayTimeMode::crossfade);
            time.setTarget (1000.0 + i / 10.0);
        }
        time.next();
        sum += time.read (line, 0, Interpolation::hermite);
        line.write (0, static_cast<float> (i % 7));
        line.advance();
    }
    REQUIRE (guard.allocations() == 0);
    CHECK (std::isfinite (sum));
}
