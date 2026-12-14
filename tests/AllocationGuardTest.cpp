// What AllocationGuard (plugkit::test_support) measures, which a plugin's realtime-safety and footprint tests read: the
// heap allocations its own thread makes while it is alive, and the bytes they still hold.

#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

using plugkit::test::AllocationGuard;

namespace
{
// What a guard reads at one moment. The checks come after the guard is gone: Catch's own may allocate.
struct Reading
{
    std::size_t allocations, bytesHeld;
};
Reading read (const AllocationGuard& guard) { return { guard.allocations(), guard.bytesHeld() }; }

// Where an allocation escapes to, so the compiler can't leave it out.
char* volatile escaped = nullptr;

// A type whose alignment is above the default, so it takes the aligned path.
struct alignas (64) Wide { char bytes[64]; };
} // namespace

TEST_CASE ("AllocationGuard counts its thread's allocations and the bytes they hold, freed ones given back")
{
    Reading before {}, held {}, freed {};
    {
        const AllocationGuard guard { AllocationGuard::Purpose::footprint };
        before = read (guard);
        auto block = std::make_unique<char[]> (1000);
        escaped = block.get();
        held = read (guard);
        block.reset();
        freed = read (guard);
    }
    CHECK (before.allocations == 0);
    CHECK (before.bytesHeld == 0);
    CHECK (held.allocations == 1);
    CHECK (held.bytesHeld >= 1000);
    CHECK (freed.allocations == 1);
    CHECK (freed.bytesHeld == 0);
}

TEST_CASE ("AllocationGuard counts nothing another thread allocates")
{
    std::atomic<bool> go { false }, allocated { false };
    std::thread other ([&] {
        while (! go)
            std::this_thread::yield();
        std::vector<char> elsewhere (1000);
        char* volatile kept = elsewhere.data(); // escapes, so it isn't left out
        (void) kept;
        allocated = true;
        while (go)
            std::this_thread::yield();
    });
    Reading after {};
    {
        const AllocationGuard guard { AllocationGuard::Purpose::footprint };
        go = true;
        while (! allocated)
            std::this_thread::yield();
        after = read (guard);
        go = false;
    }
    other.join();
    CHECK (after.allocations == 0);
    CHECK (after.bytesHeld == 0);
}

// An over-aligned type takes the aligned path, and its bytes go back when it is freed.
TEST_CASE ("AllocationGuard counts an over-aligned allocation and gives its bytes back when it is freed")
{
    Reading held {}, freed {};
    {
        const AllocationGuard guard { AllocationGuard::Purpose::footprint };
        auto wide = std::make_unique<Wide> ();
        escaped = wide->bytes;
        held = read (guard);
        wide.reset ();
        freed = read (guard);
    }
    CHECK (held.allocations == 1);
    CHECK (held.bytesHeld >= 64);
    CHECK (freed.allocations == 1);
    CHECK (freed.bytesHeld == 0);
}

// A new guard starts from zero, and freeing a block it did not make leaves its bytes at zero.
TEST_CASE ("A new AllocationGuard starts from zero, and freeing a block made before it leaves its bytes at zero")
{
    std::unique_ptr<char[]> early;
    {
        const AllocationGuard first { AllocationGuard::Purpose::footprint };
        early = std::make_unique<char[]> (1000);
        escaped = early.get ();
    }
    Reading start {}, after {};
    {
        const AllocationGuard second { AllocationGuard::Purpose::footprint };
        start = read (second);
        early.reset ();
        after = read (second);
    }
    CHECK (start.allocations == 0);
    CHECK (start.bytesHeld == 0);
    CHECK (after.allocations == 0);
    CHECK (after.bytesHeld == 0);
}
