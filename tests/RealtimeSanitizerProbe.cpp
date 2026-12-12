// Under RealtimeSanitizer (scripts/check.sh rtsan), what a realtime AllocationGuard reports: the probe makes one call
// that isn't realtime-safe, named by its argument, and tests/CMakeLists.txt checks that RealtimeSanitizer reports it,
// or, for the cases a guard leaves alone, that it doesn't.

#include "plugkit/test/AllocationGuard.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

using plugkit::test::AllocationGuard;

namespace
{
// Where a block escapes to, so the compiler can't leave the allocation out.
void* volatile escaped = nullptr;
std::mutex mutex;
std::condition_variable condition;

void allocate() { escaped = std::malloc (64); }
void release()
{
    std::free (escaped);
    escaped = nullptr;
}

bool run (const char* call)
{
    const auto is = [call] (const char* name) { return std::strcmp (call, name) == 0; };
    if (is ("malloc"))
    {
        const AllocationGuard guard;
        allocate();
    }
    else if (is ("calloc"))
    {
        const AllocationGuard guard;
        escaped = std::calloc (16, 4);
    }
    else if (is ("realloc"))
    {
        allocate();
        const AllocationGuard guard;
        escaped = std::realloc (escaped, 4096);
    }
    else if (is ("free"))
    {
        allocate();
        const AllocationGuard guard;
        release();
    }
    else if (is ("mutex"))
    {
        const AllocationGuard guard;
        const std::lock_guard lock (mutex);
    }
    else if (is ("condition_variable"))
    {
        std::unique_lock lock (mutex);
        const AllocationGuard guard;
        condition.wait_for (lock, std::chrono::milliseconds (1));
    }
    // What a realtime guard leaves alone: what its thread does after its counts are read, and a footprint guard.
    else if (is ("after-read"))
    {
        const AllocationGuard guard;
        if (guard.allocations() != 0)
            return false;
        allocate();
    }
    else if (is ("footprint"))
    {
        const AllocationGuard guard { AllocationGuard::Purpose::footprint };
        allocate();
        if (guard.allocations() != 0) // malloc isn't operator new: a footprint guard doesn't count it
            return false;
    }
    else
    {
        std::fprintf (stderr, "No such call: %s\n", call);
        return false;
    }
    release();
    return true;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf (stderr, "usage: %s <call>\n", argv[0]);
        return 2;
    }
    if (! run (argv[1]))
        return 1;
    std::printf ("%s: nothing reported\n", argv[1]);
    return 0;
}
