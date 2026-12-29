#include "plugkit/VuDetector.h"
#include "plugkit/test/AllocationGuard.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

TEST_CASE ("VU detector reaches 99 percent in 300 ms and reads a sine in peak-equivalent units")
{
    for (int rate : { 44100, 48000, 96000, 192000 })
    {
        CAPTURE (rate);
        plugkit::VuDetector detector;
        detector.prepare (rate);
        std::vector<float> samples (static_cast<std::size_t> (rate));
        constexpr double minus18 = 0.125892541;
        for (int i = 0; i < rate; ++i)
            samples[static_cast<std::size_t> (i)] = static_cast<float> (minus18 * std::sin (2.0 * std::numbers::pi * 997.0 * i / rate));
        const float* channel = samples.data();
        detector.process (&channel, 1, 3 * rate / 10);
        CHECK (detector.levels()[0] == Catch::Approx (0.99 * minus18).margin (0.0002));
        CHECK (detector.levels()[0] == detector.levels()[1]);
        channel += 3 * rate / 10;
        detector.process (&channel, 1, 7 * rate / 10);
        CHECK (detector.levels()[0] == Catch::Approx (minus18).margin (0.0001));
    }
}

TEST_CASE ("VU stereo channels, block independence, release, reset and allocation safety")
{
    plugkit::VuDetector split, whole;
    split.prepare (48000);
    whole.prepare (48000);
    std::array<float, 480> left {}, right {};
    for (int i = 0; i < 480; ++i)
    {
        left[static_cast<std::size_t> (i)] = i % 2 == 0 ? 0.2f : -0.2f;
        right[static_cast<std::size_t> (i)] = -0.1f;
    }
    const float* stereo[] { left.data(), right.data() };
    {
        plugkit::test::AllocationGuard guard;
        for (int i = 0; i < 100; ++i)
        {
            whole.process (stereo, 2, 480);
            split.process (stereo, 2, 73);
            const float* rest[] { left.data() + 73, right.data() + 73 };
            split.process (rest, 2, 407);
        }
        CHECK (guard.allocations() == 0);
    }
    CHECK (whole.levels() == split.levels());
    CHECK (whole.levels()[0] == Catch::Approx (2 * whole.levels()[1]));
    left.fill (0.0f);
    right.fill (0.0f);
    for (int i = 0; i < 30; ++i) whole.process (stereo, 2, 480);
    CHECK (whole.levels()[0] == Catch::Approx (0.01 * split.levels()[0]).margin (0.0001));
    whole.reset();
    CHECK (whole.levels()[0] == 0);
    CHECK (whole.levels()[1] == 0);
}

TEST_CASE ("VU detector guards: a non-finite sample reads as silence and does not stick")
{
    constexpr int samples = 480;
    std::array<float, samples> badLeft {}, badRight {}, twinLeft {}, twinRight {};
    badLeft.fill (0.5f);
    badRight.fill (-0.25f);
    twinLeft.fill (0.5f);
    twinRight.fill (-0.25f);
    badLeft[100] = std::numeric_limits<float>::quiet_NaN();
    badLeft[101] = std::numeric_limits<float>::infinity();
    badLeft[102] = -std::numeric_limits<float>::infinity();
    badRight[200] = std::numeric_limits<float>::quiet_NaN();
    twinLeft[100] = 0.0f;
    twinLeft[101] = 0.0f;
    twinLeft[102] = 0.0f;
    twinRight[200] = 0.0f;
    const float* badChannels[] { badLeft.data(), badRight.data() };
    const float* twinChannels[] { twinLeft.data(), twinRight.data() };
    plugkit::VuDetector bad, twin;
    bad.prepare (48000);
    twin.prepare (48000);
    for (int i = 0; i < 10; ++i)
    {
        bad.process (badChannels, 2, samples);
        twin.process (twinChannels, 2, samples);
    }
    CHECK (bad.levels() == twin.levels());
    CHECK (std::isfinite (bad.levels()[0]));
    CHECK (std::isfinite (bad.levels()[1]));
    CHECK (bad.levels()[0] > 0.0f);
    CHECK (bad.levels()[1] > 0.0f);
}

TEST_CASE ("VU detector guards: no channels or no audio clears it, extra channels are ignored, and a rate below 1 Hz reads as 1 Hz")
{
    std::array<float, 480> left {}, right {};
    left.fill (0.5f);
    right.fill (-0.25f);
    const float* stereo[] { left.data(), right.data() };
    {
        plugkit::VuDetector detector;
        detector.prepare (48000);
        for (int i = 0; i < 10; ++i)
            detector.process (stereo, 2, 480);
        detector.process (stereo, 0, 480);
        CHECK (detector.levels()[0] == 0.0f);
        CHECK (detector.levels()[1] == 0.0f);
    }
    {
        plugkit::VuDetector detector;
        detector.prepare (48000);
        for (int i = 0; i < 10; ++i)
            detector.process (stereo, 2, 480);
        detector.process (nullptr, 2, 480);
        CHECK (detector.levels()[0] == 0.0f);
        CHECK (detector.levels()[1] == 0.0f);
    }
    std::array<float, 480> side1 {}, side2 {};
    side1.fill (1.0f);
    side2.fill (1.0f);
    const float* four[] { left.data(), right.data(), side1.data(), side2.data() };
    plugkit::VuDetector withFour, withTwo;
    withFour.prepare (48000);
    withTwo.prepare (48000);
    for (int i = 0; i < 10; ++i)
    {
        withFour.process (four, 4, 480);
        withTwo.process (stereo, 2, 480);
    }
    CHECK (withFour.levels() == withTwo.levels());
    std::array<float, 4> mono {};
    mono.fill (0.5f);
    for (double rate : { 0.0, -1.0, -48000.0 })
    {
        CAPTURE (rate);
        plugkit::VuDetector detector;
        detector.prepare (rate);
        const float* channel = mono.data();
        detector.process (&channel, 1, 4);
        CHECK (detector.levels()[0] == Catch::Approx (0.5 * std::numbers::pi / 2).epsilon (1e-6));
        CHECK (detector.levels()[1] == Catch::Approx (0.5 * std::numbers::pi / 2).epsilon (1e-6));
    }
}
