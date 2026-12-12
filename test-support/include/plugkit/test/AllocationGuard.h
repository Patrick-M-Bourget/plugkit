#pragma once

// Copied from eq1's tests/engine/AllocationGuard.h (eq1 at dbb1127); listed in eq1#231. Test-only, in
// plugkit::test_support: it replaces operator new and delete in the test executable that links it.

#include <cstddef>

namespace plugkit::test
{

// Counts heap allocations made on the current thread while it is alive, and the bytes they hold:
// what the allocator gave out, less what the thread freed meanwhile. It counts what goes through operator new only.
//
// A realtime guard (the default, for a realtime-safety test) also marks its thread as the audio thread for
// RealtimeSanitizer, in a build with -fsanitize=realtime (scripts/check.sh rtsan): there, any allocation (malloc,
// calloc, realloc and the rest, a library's too), lock, condition-variable wait or blocking system call the thread
// makes stops the test with a report and a stack trace. It marks the thread from its construction until its counts
// are first read or it goes, whichever comes first, so a test's checks after the guarded code, which may allocate,
// aren't reported. A footprint guard, for a test that measures what guarded code allocates, only counts.
class AllocationGuard
{
public:
    enum class Purpose
    {
        realtime,
        footprint
    };

    explicit AllocationGuard (Purpose purpose = Purpose::realtime);
    ~AllocationGuard();
    AllocationGuard (const AllocationGuard&) = delete;
    AllocationGuard& operator= (const AllocationGuard&) = delete;

    std::size_t allocations() const;
    std::size_t bytesHeld() const;
};

} // namespace plugkit::test
