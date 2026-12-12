// The feedback-path kit (FeedbackLoop.h): a LoopStage with everything off passes bit for bit and with everything on is
// its parts in order; echoes decay or hold exactly as the feedback says with no saturation; feedback above 100% stays
// bounded and finite with no DC build-up; Straight, Cross-feed, Ping-pong and Mid/Side put each echo on the expected
// channel at the expected time; Loop Stage corners are those corners through prepare (set before it, or re-prepared
// at a new rate) and off again at 0; and nothing allocates once prepared.

#include "plugkit/FeedbackLoop.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

using namespace plugkit;

namespace
{
constexpr double sampleRate = 48000.0;

// A loop with its stages bare: no DC blocker and the soft limit at its default ceiling (1), which an echo under 1
// passes unchanged.
void bare (FeedbackLoop& loop)
{
    for (int ch = 0; ch < loop.getNumChannels(); ++ch)
        loop.stage (ch).setDcBlocker (false);
}

// Runs an impulse of left and right at sample 0 through the loop for numSamples, every channel at delays.
std::vector<std::array<float, 2>> impulse (FeedbackLoop& loop, float left, float right, std::array<double, 2> delays, int numSamples)
{
    std::vector<std::array<float, 2>> out (static_cast<std::size_t> (numSamples));
    for (int n = 0; n < numSamples; ++n)
    {
        const std::array<float, 2> in { n == 0 ? left : 0.0f, n == 0 ? right : 0.0f };
        loop.processSample (in.data(), out[static_cast<std::size_t> (n)].data(), delays.data(), Interpolation::linear);
    }
    return out;
}
} // namespace

TEST_CASE ("A Loop Stage with every part off passes its input bit for bit", "[feedback]")
{
    LoopStage stage;
    stage.prepare (sampleRate);
    stage.setDcBlocker (false);
    stage.setCeiling (0.0);
    std::mt19937 random (7);
    std::uniform_real_distribution<float> any (-8.0f, 8.0f);
    for (int n = 0; n < 10000; ++n)
    {
        const float x = any (random);
        REQUIRE (stage.process (x) == x);
    }
}

TEST_CASE ("A Loop Stage is its low cut, high cut, saturation, DC blocker and soft limit, in that order", "[feedback]")
{
    LoopStage stage;
    stage.prepare (sampleRate);
    stage.setLowCut (120.0);
    stage.setHighCut (3000.0);
    stage.setDrive (3.0);
    stage.setCeiling (0.8);

    const auto low = onePole (120.0, sampleRate);
    const auto high = onePole (3000.0, sampleRate);
    const auto dc = onePole (DcBlocker::defaultCorner, sampleRate);
    OnePoleState lowState, highState, dcState;
    saturation::AntiAliased antiAliased;

    std::mt19937 random (11);
    std::uniform_real_distribution<float> any (-2.0f, 2.0f);
    for (int n = 0; n < 20000; ++n)
    {
        const float x = any (random);
        double y = lowState.highPass (low, static_cast<double> (x));
        y = highState.lowPass (high, y);
        const double driven = 3.0 * y;
        y = (driven + antiAliased.process (driven)) / 3.0;
        y = dcState.highPass (dc, y);
        y = 0.8 * saturation::shape (y / 0.8);
        REQUIRE (stage.process (x) == static_cast<float> (y));
    }
}

TEST_CASE ("Saturation passes a quiet echo unchanged and rounds off a loud one", "[feedback]")
{
    LoopStage stage;
    stage.prepare (sampleRate);
    stage.setDcBlocker (false);
    stage.setCeiling (0.0);
    stage.setDrive (2.0);

    for (int n = 0; n < 1000; ++n)
    {
        const float x = 0.49f * static_cast<float> (std::sin (0.01 * n));
        REQUIRE (stage.process (x) == x);
    }
    double loudest = 0.0;
    for (int n = 0; n < 1000; ++n)
        loudest = std::max (loudest, std::abs (static_cast<double> (stage.process (static_cast<float> (4.0 * std::sin (0.01 * n))))));
    CHECK (loudest < 1.05); // driven toward 2 and scaled back by 1/2, the ADAA a touch over at the turns
    CHECK (loudest > 0.9);
}

// The two corners a Loop Stage is set with before prepare (so prepare has to re-derive the coefficients) and after a
// re-prepare at a new rate (so the old-rate coefficients must be re-derived too) are those corners at that rate.
TEST_CASE ("Loop Stage corners set before prepare, or prepared again at a new rate, are those corners at that rate", "[feedback]")
{
    SECTION ("Set before prepare")
    {
        LoopStage early, late;
        early.setLowCut (120.0);
        early.setHighCut (3000.0);
        early.prepare (48000.0);
        late.prepare (48000.0);
        late.setLowCut (120.0);
        late.setHighCut (3000.0);
        early.setDcBlocker (false);
        early.setCeiling (0.0);
        late.setDcBlocker (false);
        late.setCeiling (0.0);

        std::mt19937 random (101);
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        int differing = 0;
        for (int n = 0; n < 2000; ++n)
        {
            const float x = noise (random);
            const float e = early.process (x);
            const float l = late.process (x);
            REQUIRE (e == l);
            if (e != x)
                ++differing;
        }
        CHECK (differing > 1000); // the comparison is not vacuous: most samples really are cut
    }
    SECTION ("Prepared again at a new rate")
    {
        constexpr double newRate = 96000.0;
        LoopStage moved, fresh;
        moved.prepare (48000.0);
        moved.setLowCut (120.0);
        moved.setHighCut (3000.0);
        moved.setDcBlocker (false);
        moved.setCeiling (0.0);
        fresh.prepare (newRate);
        fresh.setLowCut (120.0);
        fresh.setHighCut (3000.0);
        fresh.setDcBlocker (false);
        fresh.setCeiling (0.0);

        std::mt19937 random (102);
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        for (int n = 0; n < 500; ++n)
            moved.process (noise (random));
        moved.prepare (newRate);
        for (int n = 0; n < 2000; ++n)
        {
            const float x = noise (random);
            REQUIRE (moved.process (x) == fresh.process (x));
        }
        CHECK (moved.getLowCut() == 120.0);
        CHECK (moved.getHighCut() == 3000.0);
    }
}

// A corner set back to 0 is off again, bit for bit: the Hz is checked, not the coefficients.
TEST_CASE ("Loop Stage corners set back to 0 are off again, bit for bit", "[feedback]")
{
    LoopStage stage;
    stage.prepare (48000.0);
    stage.setDcBlocker (false);
    stage.setCeiling (0.0);
    stage.setLowCut (120.0);
    stage.setHighCut (3000.0);

    std::mt19937 random (103);
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
    int differing = 0;
    for (int n = 0; n < 1000; ++n)
    {
        const float x = noise (random);
        if (stage.process (x) != x)
            ++differing;
    }
    CHECK (differing > 0); // the cuts really are on before they are switched off

    stage.setLowCut (0.0);
    stage.setHighCut (0.0);
    for (int n = 0; n < 10000; ++n)
    {
        const float x = noise (random);
        REQUIRE (stage.process (x) == x);
    }
}

TEST_CASE ("With feedback up to 100% and no saturation, echoes decay or hold exactly as the feedback says", "[feedback]")
{
    const double feedback = GENERATE (0.0, 0.25, 0.5, 0.9, 1.0);
    const int channels = GENERATE (1, 2);
    const int delay = GENERATE (1, 2, 37, 4800);
    CAPTURE (feedback, channels, delay);
    constexpr int echoes = 12;

    FeedbackLoop loop;
    loop.prepare (channels, 0.2, sampleRate);
    bare (loop);
    loop.setFeedback (feedback);
    const auto out = impulse (loop, 0.5f, -0.25f, { static_cast<double> (delay), static_cast<double> (delay) }, delay * echoes + 1);

    // Each echo is the last one times the feedback, in the same arithmetic the loop does.
    std::array<float, 2> expected { 0.5f, -0.25f };
    for (std::size_t n = 0; n < out.size(); ++n)
    {
        const bool echo = n > 0 && n % static_cast<std::size_t> (delay) == 0;
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            REQUIRE (out[n][c] == (echo ? expected[c] : 0.0f));
        }
        if (echo)
            for (auto& e : expected)
                e = static_cast<float> (feedback * static_cast<double> (e));
    }
    if (feedback == 1.0)
        CHECK (expected[0] == 0.5f);
}

TEST_CASE ("Feedback above 100% stays bounded and finite with no DC build-up", "[feedback]")
{
    const double feedback = GENERATE (1.2, 2.0);
    const auto routing = GENERATE (FeedbackRouting::straight, FeedbackRouting::crossFeed, FeedbackRouting::pingPong);
    const auto channels = GENERATE (LoopChannels::leftRight, LoopChannels::midSide);
    const double drive = GENERATE (0.0, 4.0);
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::hermite);
    CAPTURE (feedback, static_cast<int> (routing), static_cast<int> (channels), drive, static_cast<int> (interpolation));

    FeedbackLoop loop;
    loop.prepare (2, 0.5, sampleRate);
    loop.setFeedback (feedback);
    loop.setRouting (routing);
    loop.setChannels (channels);
    for (int ch = 0; ch < 2; ++ch)
    {
        loop.stage (ch).setDrive (drive);
        loop.stage (ch).setHighCut (6000.0);
    }

    // Half a second of noise on a DC offset, then 20 s of silence, which the loop fills by itself.
    constexpr double maxInput = 0.8;
    // A Hermite read between samples can overshoot what is in the line by up to a quarter.
    const double bound = loop.outputBound (maxInput) * (interpolation == Interpolation::hermite ? 1.25 : 1.0);
    const std::array<double, 2> delays { 0.0113 * sampleRate, 0.0171 * sampleRate };
    std::mt19937 random (3);
    std::uniform_real_distribution<float> noise (-0.5f, 0.5f);
    const int loud = static_cast<int> (0.5 * sampleRate);
    const int total = static_cast<int> (20.5 * sampleRate);
    const int lastSecond = total - static_cast<int> (sampleRate);
    std::array<double, 2> sum {};
    std::array<double, 2> squares {};
    double peak = 0.0;
    for (int n = 0; n < total; ++n)
    {
        std::array<float, 2> in {};
        if (n < loud)
            in = { 0.3f + noise (random), 0.3f + noise (random) };
        std::array<float, 2> out {};
        loop.processSample (in.data(), out.data(), delays.data(), interpolation);
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            REQUIRE (std::isfinite (out[ch]));
            peak = std::max (peak, std::abs (static_cast<double> (out[ch])));
            if (n >= lastSecond)
            {
                sum[ch] += out[ch];
                squares[ch] += static_cast<double> (out[ch]) * out[ch];
            }
        }
    }
    CHECK (peak <= bound * (1.0 + 1e-6));
    const double count = static_cast<double> (total - lastSecond);
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        const double mean = sum[ch] / count;
        const double rms = std::sqrt (squares[ch] / count);
        CAPTURE (ch, mean, rms);
        CHECK (std::abs (mean) < 0.01 + 0.02 * rms);
    }
}

TEST_CASE ("Straight, Cross-feed, Ping-pong and Mid/Side put each echo on the expected channel at the expected time", "[feedback]")
{
    constexpr int delay = 100;
    constexpr double feedback = 0.5;
    constexpr int echoes = 6;
    const int length = delay * echoes + 1;

    // The expected echoes, as (channel, amplitude) at each multiple of the delay; every other sample is silent.
    const auto check = [&] (const std::vector<std::array<float, 2>>& out, auto expectedAt) {
        for (int n = 0; n < length; ++n)
        {
            std::array<double, 2> expected {};
            if (n > 0 && n % delay == 0)
                expected = expectedAt (n / delay);
            for (std::size_t ch = 0; ch < 2; ++ch)
            {
                CAPTURE (n, ch);
                REQUIRE (std::abs (static_cast<double> (out[static_cast<std::size_t> (n)][ch]) - expected[ch]) <= 1e-7);
            }
        }
    };
    const auto make = [&] (FeedbackRouting routing, LoopChannels channels) {
        FeedbackLoop loop;
        loop.prepare (2, 0.1, sampleRate);
        bare (loop);
        loop.setFeedback (feedback);
        loop.setRouting (routing);
        loop.setChannels (channels);
        return loop;
    };
    const auto gain = [&] (int echo) { return std::pow (feedback, echo - 1); };

    SECTION ("Straight keeps each echo on its own side")
    {
        auto loop = make (FeedbackRouting::straight, LoopChannels::leftRight);
        check (impulse (loop, 0.5f, 0.0f, { delay, delay }, length), [&] (int k) { return std::array<double, 2> { 0.5 * gain (k), 0.0 }; });
    }
    SECTION ("Cross-feed puts the first echo on the input's side, then alternates")
    {
        auto loop = make (FeedbackRouting::crossFeed, LoopChannels::leftRight);
        check (impulse (loop, 0.0f, 0.5f, { delay, delay }, length), [&] (int k) {
            return k % 2 == 1 ? std::array<double, 2> { 0.0, 0.5 * gain (k) } : std::array<double, 2> { 0.5 * gain (k), 0.0 };
        });
    }
    SECTION ("Ping-pong starts on the left whichever side the input is on, then alternates")
    {
        const bool fromRight = GENERATE (false, true);
        auto loop = make (FeedbackRouting::pingPong, LoopChannels::leftRight);
        check (impulse (loop, fromRight ? 0.0f : 0.5f, fromRight ? 0.5f : 0.0f, { delay, delay }, length), [&] (int k) {
            return k % 2 == 1 ? std::array<double, 2> { 0.25 * gain (k), 0.0 } : std::array<double, 2> { 0.0, 0.25 * gain (k) };
        });
    }
    SECTION ("Ping-pong bounces on Left and Right even with Mid/Side chosen")
    {
        auto loop = make (FeedbackRouting::pingPong, LoopChannels::midSide);
        check (impulse (loop, 0.5f, 0.0f, { delay, delay }, length), [&] (int k) {
            return k % 2 == 1 ? std::array<double, 2> { 0.25 * gain (k), 0.0 } : std::array<double, 2> { 0.0, 0.25 * gain (k) };
        });
    }
    SECTION ("Mid/Side at one delay decodes back to the input's side")
    {
        auto loop = make (FeedbackRouting::straight, LoopChannels::midSide);
        check (impulse (loop, 0.5f, 0.0f, { delay, delay }, length), [&] (int k) { return std::array<double, 2> { 0.5 * gain (k), 0.0 }; });
    }
    SECTION ("Mid/Side with the Side at twice the delay: the Mid echoes on both sides, the Side's every other one")
    {
        auto loop = make (FeedbackRouting::straight, LoopChannels::midSide);
        // Left alone at 0.5 is Mid 0.25 and Side 0.25. The Mid echoes every delay, the Side every two.
        check (impulse (loop, 0.5f, 0.0f, { delay, 2.0 * delay }, length), [&] (int k) {
            const double mid = 0.25 * gain (k);
            const double side = k % 2 == 0 ? 0.25 * gain (k / 2) : 0.0;
            return std::array<double, 2> { mid + side, mid - side };
        });
    }
    SECTION ("Mono passes every routing through on its one channel")
    {
        const auto routing = GENERATE (FeedbackRouting::straight, FeedbackRouting::crossFeed, FeedbackRouting::pingPong);
        FeedbackLoop loop;
        loop.prepare (1, 0.1, sampleRate);
        bare (loop);
        loop.setFeedback (feedback);
        loop.setRouting (routing);
        float last = 0.5f;
        for (int n = 0; n < length; ++n)
        {
            const float in = n == 0 ? 0.5f : 0.0f;
            float out = 0.0f;
            loop.processSample (&in, &out, static_cast<double> (delay), Interpolation::linear);
            if (n > 0 && n % delay == 0)
            {
                REQUIRE (out == last);
                last = static_cast<float> (feedback * static_cast<double> (last));
            }
            else
                REQUIRE (out == 0.0f);
        }
    }
}

TEST_CASE ("A block through the loop matches it a sample at a time, and reset() clears it", "[feedback]")
{
    const auto setUp = [] (FeedbackLoop& loop) {
        loop.prepare (2, 0.1, sampleRate);
        loop.setFeedback (0.7);
        loop.setRouting (FeedbackRouting::crossFeed);
        loop.stage (0).setHighCut (4000.0);
        loop.stage (1).setDrive (2.0);
    };
    FeedbackLoop byBlock, bySample;
    setUp (byBlock);
    setUp (bySample);

    std::mt19937 random (5);
    std::uniform_real_distribution<float> noise (-0.5f, 0.5f);
    std::vector<float> left (4096), right (4096);
    for (std::size_t n = 0; n < left.size(); ++n)
    {
        left[n] = noise (random);
        right[n] = noise (random);
    }
    auto blockLeft = left;
    auto blockRight = right;
    std::array<float*, 2> channels { blockLeft.data(), blockRight.data() };
    byBlock.process ({ channels.data(), 2, 4096 }, 333.5, Interpolation::lagrange);
    for (std::size_t n = 0; n < left.size(); ++n)
    {
        const std::array<float, 2> in { left[n], right[n] };
        std::array<float, 2> out {};
        bySample.processSample (in.data(), out.data(), 333.5, Interpolation::lagrange);
        REQUIRE (out[0] == blockLeft[n]);
        REQUIRE (out[1] == blockRight[n]);
    }

    byBlock.reset();
    const std::array<float, 2> silence {};
    for (int n = 0; n < 5000; ++n)
    {
        std::array<float, 2> out {};
        byBlock.processSample (silence.data(), out.data(), 333.5, Interpolation::lagrange);
        REQUIRE (out[0] == 0.0f);
        REQUIRE (out[1] == 0.0f);
    }
}

TEST_CASE ("The feedback loop allocates nothing once prepared", "[feedback]")
{
    FeedbackLoop loop;
    loop.prepare (2, 1.0, sampleRate);
    std::vector<float> left (512, 0.25f), right (512, -0.25f);
    std::array<float*, 2> channels { left.data(), right.data() };

    test::AllocationGuard guard;
    loop.setFeedback (1.5);
    loop.setRouting (FeedbackRouting::pingPong);
    loop.setChannels (LoopChannels::midSide);
    for (int ch = 0; ch < 2; ++ch)
    {
        loop.stage (ch).setLowCut (80.0);
        loop.stage (ch).setHighCut (5000.0);
        loop.stage (ch).setDrive (2.0);
        loop.stage (ch).setCeiling (0.5);
    }
    for (int block = 0; block < 200; ++block)
        loop.process ({ channels.data(), 2, 512 }, 1000.25, Interpolation::hermite);
    const std::array<float, 2> in { 0.1f, 0.2f };
    const std::array<double, 2> delays { 300.0, 700.0 };
    std::array<float, 2> out {};
    loop.processSample (in.data(), out.data(), delays.data(), Interpolation::linear);
    loop.reset();
    CHECK (guard.allocations() == 0);
}
