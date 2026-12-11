// TapRing: its capacity at each sample rate, a prepare that grows it or keeps it, order, dropping when full, skip, and
// a pop that finds no ring.

#include "plugkit/RunGrid.h"
#include "plugkit/TapRing.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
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
