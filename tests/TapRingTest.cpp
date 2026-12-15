// TapRing: its capacity at each sample rate, a prepare that grows it or keeps it, order, dropping when full, skip, a
// pop that finds no ring, order across many wraps, a reader on another thread while the ring is prepared again or
// skipped, and no allocation outside a prepare that grows it. MeanTap: the mean of a piece's channels, non-finite and
// channel-less pieces as silence, and no allocation to push.

#include "plugkit/RunGrid.h"
#include "plugkit/TapRing.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <limits>
#include <thread>
#include <vector>

using SampleRing = plugkit::TapRing<float, 1>;
using RunRing = plugkit::TapRing<int, plugkit::runSamples>;

TEST_CASE ("A tap ring holds the smallest power of two of items covering 150 ms")
{
    // 150 ms at 48 kHz is 7200 samples: 8192.
    CHECK (SampleRing::capacityFor (48000.0) == 8192);
    CHECK (SampleRing::capacityFor (44100.0) == 8192);
    CHECK (SampleRing::capacityFor (192000.0) == 32768);
    // Items of a 16-sample run: 7200 / 16 = 450 runs, so 512.
    CHECK (RunRing::capacityFor (48000.0) == 512);
    // Never none, however low the rate.
    CHECK (SampleRing::capacityFor (0.0) == 1);
}

TEST_CASE ("A tap ring grows on a prepare that needs more, and keeps the ring it has on one that needs less")
{
    SampleRing ring;
    CHECK (ring.capacity() == 0);
    ring.prepare (48000.0);
    CHECK (ring.capacity() == 8192);

    ring.push (1.0f);
    ring.prepare (44100.0); // needs no more: the ring, and what it holds, stay
    CHECK (ring.capacity() == 8192);
    float out = 0.0f;
    CHECK (ring.pop (&out, 1) == 1);
    CHECK (out == 1.0f);

    ring.prepare (192000.0);
    CHECK (ring.capacity() == 32768);
}

TEST_CASE ("A tap ring pops what was pushed, oldest first, from items or from a function of their index")
{
    SampleRing ring;
    ring.prepare (48000.0);
    const std::array<float, 3> items { 1.0f, 2.0f, 3.0f };
    ring.push (items.data(), 3);
    ring.push (2, [] (int i) { return 10.0f + static_cast<float> (i); });

    std::array<float, 8> out {};
    CHECK (ring.pop (out.data(), 2) == 2);
    CHECK (out[0] == 1.0f);
    CHECK (out[1] == 2.0f);
    CHECK (ring.pop (out.data(), 8) == 3);
    CHECK (out[0] == 3.0f);
    CHECK (out[1] == 10.0f);
    CHECK (out[2] == 11.0f);
    CHECK (ring.pop (out.data(), 8) == 0);
}

TEST_CASE ("A full tap ring drops new items, and calls the function only for those that fit")
{
    SampleRing ring;
    ring.prepare (1.0); // a ring of one item
    REQUIRE (ring.capacity() == 1);
    int calls = 0;
    ring.push (3, [&calls] (int i) {
        ++calls;
        return static_cast<float> (i + 1);
    });
    CHECK (calls == 1);
    ring.push (9.0f);

    std::array<float, 4> out {};
    CHECK (ring.pop (out.data(), 4) == 1);
    CHECK (out[0] == 1.0f);
}

TEST_CASE ("Skipping a tap ring drops what it holds, so the next pop returns only what is pushed after")
{
    SampleRing ring;
    ring.prepare (48000.0);
    ring.push (1.0f);
    ring.push (2.0f);
    ring.skip();
    ring.push (3.0f);
    std::array<float, 4> out {};
    CHECK (ring.pop (out.data(), 4) == 1);
    CHECK (out[0] == 3.0f);
}

TEST_CASE ("A tap ring that was never prepared pushes and pops nothing")
{
    SampleRing ring;
    ring.push (1.0f);
    ring.skip();
    float out = 0.0f;
    CHECK (ring.pop (&out, 1) == 0);
    CHECK (ring.pop (&out, -1) == 0);
}

TEST_CASE ("A tap ring keeps items in order across many wraps, pushed and popped in counts that don't divide it")
{
    // From eq1's Analyzer taps test.
    SampleRing ring;
    ring.prepare (48000.0);
    const auto capacity = ring.capacity();
    constexpr int pushSize = 1000, popSize = 777;
    std::vector<float> read (popSize);
    long long pushed = 0, popped = 0;
    while (pushed < 3LL * capacity + pushSize)
    {
        const auto from = pushed;
        ring.push (pushSize, [from] (int i) { return static_cast<float> (from + i); }); // exact in float up to 2^24
        pushed += pushSize;
        for (int count = 1; count > 0;)
        {
            count = ring.pop (read.data(), popSize);
            for (int i = 0; i < count; ++i)
                REQUIRE (read[static_cast<std::size_t> (i)] == static_cast<float> (popped + i));
            popped += count;
        }
    }
    CHECK (popped == pushed);
}

TEST_CASE ("A reader on another thread reads in order while the ring is prepared again, and while it skips")
{
    // Each item is a count that only grows, so whatever ring a pop lands on, what it reads after a skip was pushed
    // after the skip began, and every read is above the last. Under ThreadSanitizer, this also checks that the reader
    // races with nothing.
    SampleRing ring;
    ring.prepare (44100.0);
    std::atomic<long long> pushed { 0 };
    std::atomic<bool> done { false };
    std::thread reader ([&] {
        std::vector<float> read (32768);
        float last = -1.0f;
        int round = 0;
        while (! done.load())
        {
            if (++round % 8 == 0)
            {
                const auto before = pushed.load (std::memory_order_acquire);
                ring.skip();
                const auto count = ring.pop (read.data(), static_cast<int> (read.size()));
                for (int i = 0; i < count; ++i)
                {
                    REQUIRE (read[static_cast<std::size_t> (i)] >= static_cast<float> (before));
                    REQUIRE (read[static_cast<std::size_t> (i)] > last);
                    last = read[static_cast<std::size_t> (i)];
                }
            }
            const auto count = ring.pop (read.data(), static_cast<int> (read.size()));
            for (int i = 0; i < count; ++i)
            {
                REQUIRE (read[static_cast<std::size_t> (i)] > last);
                last = read[static_cast<std::size_t> (i)];
            }
        }
    });

    constexpr int pushSize = 64;
    for (int prepare = 0; prepare < 40; ++prepare)
    {
        // A host prepares the Engine again between blocks, not during one: from 44.1 kHz up to 192 kHz and back.
        ring.prepare (prepare % 3 == 0 ? 44100.0 : prepare % 3 == 1 ? 96000.0 : 192000.0);
        for (int block = 0; block < 256; ++block)
        {
            const auto from = pushed.load (std::memory_order_relaxed);
            ring.push (pushSize, [from] (int i) { return static_cast<float> (from + i); });
            pushed.store (from + pushSize, std::memory_order_release);
        }
    }
    done = true;
    reader.join();
    CHECK (ring.capacity() == 32768);
}

TEST_CASE ("A tap ring allocates nothing to push, pop or skip, or on a prepare that needs no more")
{
    RunRing ring;
    ring.prepare (96000.0);
    std::array<int, 64> items {}, out {};
    plugkit::test::AllocationGuard guard;
    for (int round = 0; round < 100; ++round)
    {
        ring.push (round);
        ring.push (items.data(), 64);
        ring.push (16, [round] (int i) { return round + i; });
        ring.pop (out.data(), 64);
        if (round % 10 == 0)
            ring.skip();
        ring.prepare (48000.0);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("A mean tap pushes the mean of a piece's channels, silence for a non-finite mean and for a piece with no channels")
{
    plugkit::MeanTap tap;
    tap.prepare (48000.0);

    // Four channels whose mean is exact in float.
    const float ch0[] = { 1.0f, 2.0f, 3.0f, -4.0f };
    const float ch1[] = { 3.0f, 2.0f, -3.0f, 0.0f };
    const float ch2[] = { 0.0f, 4.0f, 0.0f, 0.0f };
    const float ch3[] = { 4.0f, 0.0f, 0.0f, -4.0f };
    const float* channels[] = { ch0, ch1, ch2, ch3 };
    tap.push (plugkit::ConstAudioBlock { channels, 4, 4 });

    std::vector<float> destination (16, 1.0f);
    const int returned = tap.pop (destination.data(), 16);
    CHECK (returned == 4);
    CHECK (std::vector<float> (destination.begin(), destination.begin() + returned) == std::vector<float> { 2.0f, 2.0f, 0.0f, -2.0f });

    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const float left[] = { nan, inf, 1.0f };
    const float right[] = { 0.0f, -inf, 1.0f };
    const float* stereo[] = { left, right };
    tap.push (plugkit::ConstAudioBlock { stereo, 2, 3 });
    CHECK (tap.pop (destination.data(), 16) == 3);
    CHECK (std::vector<float> (destination.begin(), destination.begin() + 3) == std::vector<float> { 0.0f, 0.0f, 1.0f });

    tap.push (plugkit::ConstAudioBlock { nullptr, 0, 5 });
    const int silentReturned = tap.pop (destination.data(), 16);
    CHECK (silentReturned == 5);
    CHECK (std::vector<float> (destination.begin(), destination.begin() + silentReturned) == std::vector<float> (5, 0.0f));

    tap.push (plugkit::ConstAudioBlock { channels, 4, 4 });
    tap.skip();
    CHECK (tap.pop (destination.data(), 16) == 0);
}

TEST_CASE ("A mean tap allocates nothing to push")
{
    plugkit::MeanTap tap;
    tap.prepare (48000.0);
    std::vector<float> samples (512, 0.25f);
    const float* channels[] = { samples.data(), samples.data() };
    plugkit::test::AllocationGuard guard;
    tap.push (plugkit::ConstAudioBlock { channels, 2, 512 });
    CHECK (guard.allocations() == 0);
}
