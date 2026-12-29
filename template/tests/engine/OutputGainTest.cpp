#include "@NAME@/Engine.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{

// Plays blocks of a constant 1.0 through engine and returns the last sample of the last block.
float playOnes (@NAME@::Engine& engine, int blocks, int blockSize = 512)
{
    std::vector<float> left, right;
    for (int block = 0; block < blocks; ++block)
    {
        left.assign (static_cast<size_t> (blockSize), 1.0f);
        right.assign (static_cast<size_t> (blockSize), 1.0f);
        float* channels[] = { left.data(), right.data() };
        engine.process (channels, 2, blockSize);
    }
    return left.back();
}

} // namespace

TEST_CASE ("Output Gain starts at its level and settles at each new level")
{
    @NAME@::Engine engine;
    engine.setSettings ({ .output = { .gainDb = -6.0 } });
    engine.prepare (48000.0, 512, 2);
    CHECK_THAT (playOnes (engine, 1), WithinRel (std::pow (10.0f, -6.0f / 20.0f), 1.0e-5f));

    engine.setSettings ({ .output = { .gainDb = 12.0 } });
    // plugkit's glide time constant is 7 ms: 100 blocks of 512 at 48 kHz is over a second.
    CHECK_THAT (playOnes (engine, 100), WithinRel (std::pow (10.0f, 12.0f / 20.0f), 1.0e-5f));
}

TEST_CASE ("Output Gain glides to a new level, with no jump")
{
    @NAME@::Engine engine;
    engine.prepare (48000.0, 512, 1);
    engine.setSettings ({ .output = { .gainDb = 24.0 } });
    std::vector<float> samples (512, 1.0f);
    float* channels[] = { samples.data() };
    engine.process (channels, 1, 512);
    CHECK (samples.front() < 1.1f);
    for (size_t i = 1; i < samples.size(); ++i)
        CHECK (samples[i] >= samples[i - 1]);
}

TEST_CASE ("An empty wet path keeps both trims and polarity at every blend, including oversized blocks")
{
    for (double mix : { 0.0, 0.5, 1.0 })
    {
        @NAME@::Engine engine;
        engine.setSettings ({ .inputGainDb = -12.0, .mix = mix, .output = { .gainDb = 6.0, .phaseInvert = true }, .autoGain = true });
        engine.prepare (48000.0, 107, 2);
        CHECK_THAT (playOnes (engine, 128), WithinAbs (-std::pow (10.0, -6.0 / 20.0), 1.0e-6));
        CHECK_THAT (engine.autoGainDb(), WithinAbs (0.0, 1.0e-6));
        engine.setSettings ({ .inputPan = 1.0 });
        CHECK_THAT (playOnes (engine, 50), WithinAbs (0.0, 1.0e-6));
    }
}

TEST_CASE ("Global Bypass restores unity regardless of trims, pan and polarity")
{
    @NAME@::Engine engine;
    engine.setSettings ({ .inputGainDb = 6.0, .inputPan = 1.0,
                          .output = { .gainDb = -24.0, .phaseInvert = true }, .globalBypass = true });
    engine.prepare (48000.0, 512, 2);
    CHECK_THAT (playOnes (engine, 1), WithinAbs (1.0f, 1.0e-6f));
}
