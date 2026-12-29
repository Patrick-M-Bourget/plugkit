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

TEST_CASE ("VU detector replaces non-finite samples with zero on distinct nonzero inputs")
{
    constexpr int rate = 48000;
    constexpr int n = 512;
    const std::array<float, 3> badValues { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
    const std::array<int, 3> badIndex { 100, 200, 300 };

    std::vector<float> leftValid (static_cast<std::size_t> (n), 0.2f);
    std::vector<float> rightValid (static_cast<std::size_t> (n), -0.1f);
    std::vector<float> leftBad = leftValid;
    std::vector<float> rightBad = rightValid;
    std::vector<float> leftZero = leftValid;
    std::vector<float> rightZero = rightValid;
    for (std::size_t i = 0; i < badValues.size(); ++i)
    {
        const auto at = static_cast<std::size_t> (badIndex[i]);
        leftBad[at] = badValues[i];
        rightBad[at] = badValues[i];
        leftZero[at] = 0.0f;
        rightZero[at] = 0.0f;
    }
    const float* badIn[] { leftBad.data(), rightBad.data() };
    const float* zeroIn[] { leftZero.data(), rightZero.data() };
    const float* validIn[] { leftValid.data(), rightValid.data() };

    plugkit::VuDetector badDetector, zeroDetector, validDetector;
    badDetector.prepare (rate);
    zeroDetector.prepare (rate);
    validDetector.prepare (rate);
    badDetector.process (badIn, 2, n);
    zeroDetector.process (zeroIn, 2, n);
    validDetector.process (validIn, 2, n);

    const auto badLevels = badDetector.levels();
    const auto zeroLevels = zeroDetector.levels();
    const auto validLevels = validDetector.levels();
    CHECK (std::isfinite (badLevels[0]));
    CHECK (std::isfinite (badLevels[1]));
    CHECK (badLevels[0] == zeroLevels[0]);
    CHECK (badLevels[1] == zeroLevels[1]);
    CHECK (badLevels[0] != 0.0f);
    CHECK (badLevels[1] != 0.0f);
    CHECK (badLevels[0] != validLevels[0]);
    CHECK (badLevels[1] != validLevels[1]);
}

TEST_CASE ("VU detector resets both readings on null audio and on zero channels")
{
    plugkit::VuDetector detector;
    detector.prepare (48000);
    std::array<float, 256> left {};
    std::array<float, 256> right {};
    left.fill (0.2f);
    right.fill (-0.1f);
    const float* stereo[] { left.data(), right.data() };

    detector.process (stereo, 2, 256);
    CHECK (detector.levels()[0] > 0.0f);
    CHECK (detector.levels()[1] > 0.0f);

    detector.process (nullptr, 2, 256);
    CHECK (detector.levels()[0] == 0.0f);
    CHECK (detector.levels()[1] == 0.0f);

    detector.process (stereo, 2, 256);
    CHECK (detector.levels()[0] > 0.0f);
    CHECK (detector.levels()[1] > 0.0f);

    detector.process (stereo, 0, 256);
    CHECK (detector.levels()[0] == 0.0f);
    CHECK (detector.levels()[1] == 0.0f);
}

TEST_CASE ("VU detector ignores channels beyond stereo")
{
    constexpr int rate = 48000;
    constexpr int n = 256;
    std::array<float, 256> left {}, right {}, extra {}, extra2 {};
    left.fill (0.2f);
    right.fill (-0.1f);
    extra.fill (50.0f);
    extra2.fill (47.0f);
    const float* stereo[] { left.data(), right.data() };
    const float* four[] { left.data(), right.data(), extra.data(), extra2.data() };

    plugkit::VuDetector stereoDetector, extraDetector;
    stereoDetector.prepare (rate);
    extraDetector.prepare (rate);
    stereoDetector.process (stereo, 2, n);
    extraDetector.process (four, 4, n);

    const auto stereoLevels = stereoDetector.levels();
    const auto extraLevels = extraDetector.levels();
    CHECK (stereoLevels[0] > 0.0f);
    CHECK (stereoLevels[1] > 0.0f);
    CHECK (stereoLevels[0] != stereoLevels[1]);
    CHECK (extraLevels[0] == stereoLevels[0]);
    CHECK (extraLevels[1] == stereoLevels[1]);
}

TEST_CASE ("VU detector clamps sub-1 Hz sample rates to the 1 Hz reference")
{
    const std::array<float, 3> leftImpulse { 0.5f, 0.5f, 0.0f };
    const std::array<float, 3> rightImpulse { 0.25f, 0.25f, 0.0f };
    const float* stereo[] { leftImpulse.data(), rightImpulse.data() };

    plugkit::VuDetector reference;
    reference.prepare (1.0);
    reference.process (stereo, 2, 3);
    const auto referenceLevels = reference.levels();
    CHECK (std::isfinite (referenceLevels[0]));
    CHECK (std::isfinite (referenceLevels[1]));
    CHECK (referenceLevels[0] != 0.0f);
    CHECK (referenceLevels[1] != 0.0f);

    for (double rate : { 0.5, 0.0, -1.0 })
    {
        CAPTURE (rate);
        plugkit::VuDetector detector;
        detector.prepare (rate);
        detector.process (stereo, 2, 3);
        const auto levels = detector.levels();
        CHECK (levels[0] == referenceLevels[0]);
        CHECK (levels[1] == referenceLevels[1]);
    }
}
