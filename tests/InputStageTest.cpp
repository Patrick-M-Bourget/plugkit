// The Input stage (InputStage.h): Input Gain within ±24 dB, Input Pan as a Left/Right balance, both gliding, and bit
// for bit at 0 dB and centred, and the peak of the processed block.

#include "plugkit/InputStage.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace plugkit;
using Catch::Matchers::WithinAbs;

namespace
{

constexpr double sampleRate = 48000.0;

// A second of 0.5 on both channels through a stage snapped to settings; the last sample of each side.
std::pair<double, double> settledLevels (const InputSettings& settings, int channels = 2)
{
    InputStage stage;
    stage.prepare (sampleRate, channels);
    stage.setSettings (settings, true);
    std::vector<float> left (48000, 0.5f), right (48000, 0.5f);
    float* pointers[] { left.data(), right.data() };
    stage.process ({ pointers, channels, 48000 });
    return { left.back(), right.back() };
}

} // namespace

TEST_CASE ("Input Gain sets the input's level, held within -24 to +24 dB")
{
    CHECK_THAT (settledLevels ({ 6.0, 0.0 }).first, WithinAbs (0.5 * std::pow (10.0, 6.0 / 20.0), 1.0e-6));
    CHECK_THAT (settledLevels ({ -12.0, 0.0 }).second, WithinAbs (0.5 * std::pow (10.0, -12.0 / 20.0), 1.0e-6));
    CHECK_THAT (settledLevels ({ 40.0, 0.0 }).first, WithinAbs (0.5 * std::pow (10.0, inputGainHighDb / 20.0), 1.0e-5));
    CHECK_THAT (settledLevels ({ -40.0, 0.0 }).first, WithinAbs (0.5 * std::pow (10.0, inputGainLowDb / 20.0), 1.0e-6));
}

TEST_CASE ("Input Pan balances Left against Right: the centre leaves both alone, the other side turns down")
{
    const auto right = settledLevels ({ 0.0, 0.5 });
    CHECK_THAT (right.first, WithinAbs (0.25, 1.0e-6));
    CHECK_THAT (right.second, WithinAbs (0.5, 1.0e-6));
    const auto left = settledLevels ({ 0.0, -1.0 });
    CHECK_THAT (left.first, WithinAbs (0.5, 1.0e-6));
    CHECK_THAT (left.second, WithinAbs (0.0, 1.0e-6));
    // On mono only the gain applies.
    CHECK_THAT (settledLevels ({ 0.0, 1.0 }, 1).first, WithinAbs (0.5, 1.0e-6));
}

TEST_CASE ("Input Gain and Pan glide to a change, and at 0 dB and centred the stage leaves the audio bit for bit")
{
    InputStage stage;
    stage.prepare (sampleRate, 2);
    std::vector<float> left (512), right (512);
    for (std::size_t i = 0; i < left.size(); ++i)
        left[i] = right[i] = static_cast<float> (std::sin (0.01 * static_cast<double> (i)));
    const auto original = left;
    float* pointers[] { left.data(), right.data() };
    stage.process ({ pointers, 2, 512 });
    CHECK (stage.isAtIdentity());
    CHECK (left == original);
    CHECK (right == original);

    // A jump to +12 dB starts from where it was: the first sample is barely louder, the change glides.
    std::vector<float> ones (4800, 1.0f), more (4800, 1.0f);
    float* steps[] { ones.data(), more.data() };
    stage.setSettings ({ 12.0, 0.0 }, false);
    stage.process ({ steps, 2, 4800 });
    CHECK (ones.front() < 1.1f);
    CHECK (ones.back() > 3.5f);
    CHECK_FALSE (stage.isAtIdentity());
}

TEST_CASE ("Input Stage processAndMeasurePeak reads the peak of the processed block on every channel")
{
    // At identity, stereo: the blocks are left as they were and the peak is the largest |sample|.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        std::vector<float> left { 0.1f, -0.7f, 0.3f }, right { 0.2f, 0.4f, -0.1f };
        const auto leftBefore = left, rightBefore = right;
        float* pointers[] { left.data(), right.data() };
        const float peak = stage.processAndMeasurePeak ({ pointers, 2, 3 });
        CHECK (peak == 0.7f);
        CHECK (left == leftBefore);
        CHECK (right == rightBefore);
    }

    // The peak only on the second channel, at the last sample.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        std::vector<float> left { 0.1f, 0.2f, 0.1f }, right { 0.0f, 0.3f, -0.9f };
        float* pointers[] { left.data(), right.data() };
        CHECK (stage.processAndMeasurePeak ({ pointers, 2, 3 }) == 0.9f);
    }

    // Mono: a 1-channel block.
    {
        InputStage stage;
        stage.prepare (sampleRate, 1);
        std::vector<float> left { 0.25f, -0.5f };
        float* pointers[] { left.data() };
        CHECK (stage.processAndMeasurePeak ({ pointers, 1, 2 }) == 0.5f);
    }

    // Snapped to +6 dB: the return equals the largest |sample| left in the block after the call.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        stage.setSettings ({ 6.0, 0.0 }, true);
        std::vector<float> left (480, 0.5f), right (480, 0.5f);
        float* pointers[] { left.data(), right.data() };
        const float peak = stage.processAndMeasurePeak ({ pointers, 2, 480 });
        float expected = 0.0f;
        for (int i = 0; i < 480; ++i)
        {
            expected = std::max (expected, std::abs (left[i]));
            expected = std::max (expected, std::abs (right[i]));
        }
        CHECK (peak == expected);
        CHECK_THAT (peak, WithinAbs (0.5 * std::pow (10.0, 6.0 / 20.0), 1.0e-5));
    }

    // Gliding: the return equals the largest |sample| left in the block after the call.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        stage.setSettings ({ 12.0, 0.0 }, false);
        std::vector<float> left (4800, 1.0f), right (4800, 1.0f);
        float* pointers[] { left.data(), right.data() };
        const float peak = stage.processAndMeasurePeak ({ pointers, 2, 4800 });
        float expected = 0.0f;
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            expected = std::max (expected, std::abs (left[i]));
            expected = std::max (expected, std::abs (right[i]));
        }
        CHECK (peak == expected);
        CHECK (peak > 3.5f);
    }

    // Non-finite, at identity: +inf zeroes the block's reading, NaN is skipped.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        std::vector<float> left { 0.5f, std::numeric_limits<float>::infinity() }, right { 0.25f, 0.25f };
        float* pointers[] { left.data(), right.data() };
        CHECK (stage.processAndMeasurePeak ({ pointers, 2, 2 }) == 0.0f);
    }
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        std::vector<float> left { 0.5f, std::numeric_limits<float>::quiet_NaN(), 0.1f }, right { 0.25f, 0.25f, 0.25f };
        float* pointers[] { left.data(), right.data() };
        CHECK (stage.processAndMeasurePeak ({ pointers, 2, 3 }) == 0.5f);
    }

    // A block of 0 samples returns 0.0f.
    {
        InputStage stage;
        stage.prepare (sampleRate, 2);
        std::vector<float> left, right;
        float* pointers[] { left.data(), right.data() };
        CHECK (stage.processAndMeasurePeak ({ pointers, 2, 0 }) == 0.0f);
    }
}
