#include "plugkit/VuDetector.h"
#include "plugkit/test/AllocationGuard.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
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
