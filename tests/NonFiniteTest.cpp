// What silenceNonFinite does to a piece of audio: every NaN and infinity becomes silence and is counted, and every
// finite sample, subnormals and the largest float included, is left exactly as it was. An Engine runs it on its input.

#include "plugkit/NonFinite.h"

#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <limits>
#include <vector>

using namespace plugkit;

namespace
{
constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
constexpr float infinity = std::numeric_limits<float>::infinity();
} // namespace

TEST_CASE ("silenceNonFinite silences NaN and infinities, counts them, and leaves finite samples exactly")
{
    const std::vector<float> finite { 0.0f, -0.0f, 0.5f, -1.0f, std::numeric_limits<float>::denorm_min(),
                                      std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest() };
    std::vector<float> samples = finite;
    CHECK (silenceNonFinite (samples.data(), static_cast<int> (samples.size())) == 0);
    CHECK (samples == finite);

    std::array<float, 6> mixed { 0.25f, notANumber, -infinity, -0.75f, infinity, -notANumber };
    CHECK (silenceNonFinite (mixed.data(), static_cast<int> (mixed.size())) == 4);
    CHECK (mixed == std::array<float, 6> { 0.25f, 0.0f, 0.0f, -0.75f, 0.0f, 0.0f });
}

TEST_CASE ("silenceNonFinite on a block covers every channel and only the block's samples")
{
    std::array<float, 4> left { notANumber, 0.5f, 0.5f, notANumber };
    std::array<float, 4> right { 0.25f, infinity, 0.25f, infinity };
    std::array<float*, 2> channels { left.data(), right.data() };
    // Three samples of each channel: the fourth is outside the block and keeps its value.
    CHECK (silenceNonFinite (AudioBlock { channels.data(), 2, 3 }) == 2);
    CHECK (left[0] == 0.0f);
    CHECK (left[1] == 0.5f);
    CHECK (right[1] == 0.0f);
    CHECK (right[2] == 0.25f);
    CHECK (std::isnan (left[3]));
    CHECK (std::isinf (right[3]));
}

TEST_CASE ("silenceNonFinite allocates nothing")
{
    std::array<float, 64> samples {};
    samples[10] = notANumber;
    test::AllocationGuard guard;
    silenceNonFinite (samples.data(), static_cast<int> (samples.size()));
    CHECK (guard.allocations() == 0);
}
