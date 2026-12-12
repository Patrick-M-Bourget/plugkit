// The detection stage, ported from comp1's tests/engine/DetectionStageTest.cpp (comp1 at 754016a). New here: External
// with no Sidechain, a non-finite Sidechain, a mono Sidechain under a stereo main, the run grid it keeps, and
// allocations. The Detection EQ inside it has its own tests, in DetectionEqTest.cpp.

#include "plugkit/Detection.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include "plugkit/Placement.h"

#include <cmath>
#include <limits>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

// The detection stage's contract with Detection Source Internal: one detection channel per main channel, each main
// channel following its own, carrying the Internal signal sample for sample. The Sidechain changes nothing.
TEST_CASE ("With Internal, each main channel follows a detection channel of its own, carrying the Internal signal")
{
    const int numChannels = GENERATE (1, 2);
    const bool withSidechain = GENERATE (false, true);
    CAPTURE (numChannels, withSidechain);
    constexpr int numSamples = 16;

    std::vector<std::vector<float>> internal, sidechainSamples (2, std::vector<float> (numSamples, 1.0f));
    for (int ch = 0; ch < numChannels; ++ch)
    {
        internal.emplace_back();
        for (int i = 0; i < numSamples; ++i)
            internal.back().push_back (0.01f * static_cast<float> ((ch + 1) * (i + 1)));
    }
    std::vector<const float*> internalChannels, sidechainChannels;
    for (const auto& channel : internal)
        internalChannels.push_back (channel.data());
    for (const auto& channel : sidechainSamples)
        sidechainChannels.push_back (channel.data());
    const ConstAudioBlock sidechain { sidechainChannels.data(), 2, numSamples };

    DetectionStage stage;
    stage.prepare (48000.0, numChannels, numSamples);
    const auto detection = stage.process ({ internalChannels.data(), numChannels, numSamples }, withSidechain ? &sidechain : nullptr);

    REQUIRE (detection.numChannels == numChannels);
    REQUIRE (detection.numSamples == numSamples);
    const auto expected = internal;
    // The detection signal is the stage's own: changing the audio afterwards, as the compressor does when it applies
    // gain, leaves it as it was.
    for (auto& channel : internal)
        for (auto& sample : channel)
            sample = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        CAPTURE (ch);
        CHECK (detection.channelFollowedBy (ch) == detection.channels[ch]);
        const float* followed = detection.channelFollowedBy (ch);
        CHECK (std::vector<float> (followed, followed + numSamples) == expected[static_cast<std::size_t> (ch)]);
    }
}

TEST_CASE ("With External, a mono main follows the louder of a stereo Sidechain's channels at each sample, and the detection signal is the Sidechain's")
{
    const std::vector<float> left { 0.5f, -0.1f, 0.0f, -0.9f }, right { -0.2f, 0.3f, -0.4f, 0.8f }, mainSamples (4, 0.25f);
    const float* sidechainChannels[] = { left.data(), right.data() };
    const float* internalChannels[] = { mainSamples.data() };
    const ConstAudioBlock sidechain { sidechainChannels, 2, 4 };

    DetectionStage stage;
    stage.prepare (48000.0, 1, 4);
    stage.setSource (DetectionSource::External);
    const auto detection = stage.process ({ internalChannels, 1, 4 }, &sidechain);

    REQUIRE (detection.numChannels == 2);
    CHECK (std::vector<float> (detection.channels[0], detection.channels[0] + 4) == left);
    CHECK (std::vector<float> (detection.channels[1], detection.channels[1] + 4) == right);
    const float* followed = detection.channelFollowedBy (0);
    CHECK (std::vector<float> (followed, followed + 4) == std::vector<float> { 0.5f, 0.3f, -0.4f, -0.9f });
}

// Stereo Placement routing: a stereo detection signal's Mid and Side, encoded as plugkit encodes them, whichever
// Placement plays; a mono detection signal is its own Mid and Side, so it drives every Placement, Side included. The
// same with External, from the Sidechain's channels.
TEST_CASE ("The detection signal carries the Mid and the Side of a stereo detection signal, and a mono one is both")
{
    const int numChannels = GENERATE (1, 2);
    const auto source = GENERATE (DetectionSource::Internal, DetectionSource::External);
    CAPTURE (numChannels, source);
    constexpr int numSamples = 16;
    std::vector<std::vector<float>> signal (static_cast<std::size_t> (numChannels));
    for (int i = 0; i < numSamples; ++i)
    {
        signal[0].push_back (0.03f * static_cast<float> (i + 1));
        if (numChannels == 2)
            signal[1].push_back (-0.01f * static_cast<float> (i * i));
    }
    std::vector<const float*> channels;
    for (const auto& channel : signal)
        channels.push_back (channel.data());
    const ConstAudioBlock block { channels.data(), numChannels, numSamples };
    // With External the main input is a stereo signal of its own, which the detection signal doesn't carry.
    const std::vector<float> mainSamples (numSamples, 0.7f);
    const float* mainChannels[] = { mainSamples.data(), mainSamples.data() };
    const bool internal = source == DetectionSource::Internal;

    DetectionStage stage;
    stage.prepare (48000.0, internal ? numChannels : 2, numSamples);
    stage.setSource (source);
    const auto detection = internal ? stage.process (block, nullptr) : stage.process ({ mainChannels, 2, numSamples }, &block);

    std::vector<float> mid, side;
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        mid.push_back (numChannels == 2 ? plugkit::encodeMid (signal[0][i], signal[1][i]) : signal[0][i]);
        side.push_back (numChannels == 2 ? plugkit::encodeSide (signal[0][i], signal[1][i]) : signal[0][i]);
    }
    CHECK (std::vector<float> (detection.mid, detection.mid + numSamples) == mid);
    CHECK (std::vector<float> (detection.side, detection.side + numSamples) == side);
}

TEST_CASE ("With External and no Sidechain, the detection signal is silence, a channel of it per main channel")
{
    const int numChannels = GENERATE (1, 2);
    CAPTURE (numChannels);
    constexpr int numSamples = 16;
    const std::vector<float> mainSamples (numSamples, 0.9f);
    const float* mainChannels[] = { mainSamples.data(), mainSamples.data() };

    DetectionStage stage;
    stage.prepare (48000.0, numChannels, numSamples);
    stage.setSource (DetectionSource::External);
    const auto detection = stage.process ({ mainChannels, numChannels, numSamples }, nullptr);

    REQUIRE (detection.numChannels == numChannels);
    const std::vector<float> silence (numSamples, 0.0f);
    for (int ch = 0; ch < numChannels; ++ch)
    {
        CAPTURE (ch);
        const float* followed = detection.channelFollowedBy (ch);
        CHECK (std::vector<float> (followed, followed + numSamples) == silence);
    }
    CHECK (std::vector<float> (detection.mid, detection.mid + numSamples) == silence);
    CHECK (std::vector<float> (detection.side, detection.side + numSamples) == silence);
}

TEST_CASE ("With External, a non-finite Sidechain sample is heard as silence")
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const std::vector<float> left { 0.5f, nan, -inf, 0.25f }, right { inf, -0.5f, 0.125f, nan }, mainSamples (4, 0.25f);
    const float* sidechainChannels[] = { left.data(), right.data() };
    const float* mainChannels[] = { mainSamples.data(), mainSamples.data() };
    const ConstAudioBlock sidechain { sidechainChannels, 2, 4 };

    DetectionStage stage;
    stage.prepare (48000.0, 2, 4);
    stage.setSource (DetectionSource::External);
    const auto detection = stage.process ({ mainChannels, 2, 4 }, &sidechain);

    CHECK (std::vector<float> (detection.channelFollowedBy (0), detection.channelFollowedBy (0) + 4) == std::vector<float> { 0.5f, 0.0f, 0.0f, 0.25f });
    CHECK (std::vector<float> (detection.channelFollowedBy (1), detection.channelFollowedBy (1) + 4) == std::vector<float> { 0.0f, -0.5f, 0.125f, 0.0f });
    for (int i = 0; i < 4; ++i)
    {
        CHECK (std::isfinite (detection.mid[i]));
        CHECK (std::isfinite (detection.side[i]));
    }
}

TEST_CASE ("With External, both channels of a stereo main follow a mono Sidechain")
{
    const std::vector<float> sidechainSamples { 0.1f, -0.2f, 0.3f, -0.4f }, mainSamples (4, 0.9f);
    const float* sidechainChannels[] = { sidechainSamples.data() };
    const float* mainChannels[] = { mainSamples.data(), mainSamples.data() };
    const ConstAudioBlock sidechain { sidechainChannels, 1, 4 };

    DetectionStage stage;
    stage.prepare (48000.0, 2, 4);
    stage.setSource (DetectionSource::External);
    const auto detection = stage.process ({ mainChannels, 2, 4 }, &sidechain);

    REQUIRE (detection.numChannels == 1);
    for (int ch = 0; ch < 2; ++ch)
    {
        CAPTURE (ch);
        CHECK (std::vector<float> (detection.channelFollowedBy (ch), detection.channelFollowedBy (ch) + 4) == sidechainSamples);
    }
}

TEST_CASE ("The detection signal carries where its first sample fell in the run grid, from the grid's start at prepare()")
{
    constexpr int maxSamples = 16;
    const std::vector<float> samples (maxSamples, 0.5f);
    const float* channels[] = { samples.data() };

    DetectionStage stage;
    stage.prepare (48000.0, 1, maxSamples);
    std::vector<int> positions;
    for (const int size : { 3, 13, 16, 5, 5, 6, 1, 15 })
        positions.push_back (stage.process ({ channels, 1, size }, nullptr).runPosition);
    CHECK (positions == std::vector<int> { 0, 3, 0, 0, 5, 10, 0, 1 });

    // A Detection Source switch keeps the grid's place, so the Detection EQ runs on without a break.
    stage.setSource (DetectionSource::External);
    CHECK (stage.process ({ channels, 1, 7 }, nullptr).runPosition == 0);
    CHECK (stage.process ({ channels, 1, 9 }, nullptr).runPosition == 7);

    stage.prepare (48000.0, 1, maxSamples);
    CHECK (stage.process ({ channels, 1, 4 }, nullptr).runPosition == 0);
}

TEST_CASE ("The detection stage never allocates once prepared, whatever the source, Sidechain or Detection EQ")
{
    constexpr int numSamples = 16;
    const std::vector<float> samples (numSamples, 0.5f);
    const float* stereo[] = { samples.data(), samples.data() };
    const ConstAudioBlock sidechain { stereo, 2, numSamples }, monoSidechain { stereo, 1, numSamples };
    DetectionEq shaped;
    shaped.highPass.on = shaped.lowPass.on = shaped.freeBand.on = true;
    shaped.freeBand.filter.gain = 6.0;

    DetectionStage stage;
    stage.prepare (48000.0, 2, numSamples);
    stage.setDetectionEq (DetectionEq {}, true);

    test::AllocationGuard guard;
    for (int run = 0; run < 256; ++run)
    {
        if (run % 64 == 0)
            stage.setDetectionEq (run % 128 == 0 ? shaped : DetectionEq {}, false);
        stage.setSource (run % 2 == 0 ? DetectionSource::Internal : DetectionSource::External);
        const auto* key = run % 3 == 0 ? nullptr : (run % 3 == 1 ? &sidechain : &monoSidechain);
        stage.process ({ stereo, run % 5 == 0 ? 1 : 2, numSamples }, key);
    }
    CHECK (guard.allocations() == 0);
}
