#include "@NAME@/Engine.h"

#include <catch2/catch_test_macros.hpp>
#include <plugkit/test/AllocationGuard.h>

#include <vector>

TEST_CASE ("Engine does not allocate while processing or taking new settings")
{
    constexpr int blockSize = 512;
    @NAME@::Engine engine;
    engine.prepare (48000.0, blockSize, 2);
    std::vector<float> left (blockSize, 0.5f), right (blockSize, -0.5f);
    float* channels[] = { left.data(), right.data() };

    plugkit::test::AllocationGuard guard;
    for (int block = 0; block < 64; ++block)
    {
        // Every setting moving every block, and blocks of every length.
        engine.setSettings ({ .inputGainDb = -0.5 * (block % 12), .inputPan = 0.1 * (block % 10), .mix = (block % 5) / 4.0,
                              .output = { .gainDb = 3.0 * (block % 17) - 24.0, .phaseInvert = block % 2 == 0 },
                              .autoGain = true, .globalBypass = block % 5 == 4 });
        engine.process (channels, 2, block % 3 == 0 ? blockSize : 1 + (block * 37) % blockSize);
    }

    REQUIRE (guard.allocations() == 0);
}
