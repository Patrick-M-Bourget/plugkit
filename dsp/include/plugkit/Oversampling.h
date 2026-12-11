#pragma once

// New in plugkit, lifted from comp1's engine/include/comp1/Settings.h and engine/include/comp1/Latency.h (comp1 at
// fb13add): the Oversampling choices, their factors and each sample rate's cap, unchanged, in namespace plugkit.

#include <algorithm>

namespace plugkit
{

// The factor a nonlinear stage's residual runs at, over the host's sample rate. In this order, which never changes, so
// a plugin can store it in its sessions as comp1 does.
enum class Oversampling
{
    x1,
    x2,
    x4,
    x8,
};

// The highest internal rate Oversampling runs at, in Hz (comp1's ADR 0001, dyn-lab's MAX_INTERNAL_RATE_HZ).
inline constexpr double maxInternalRateHz = 384000.0;

// How many times the host's sample rate an Oversampling runs at.
inline constexpr int factorOf (Oversampling oversampling) { return 1 << static_cast<int> (oversampling); }

// The largest Oversampling allowed at sampleRate: the largest whose internal rate is at or under maxInternalRateHz.
inline Oversampling maxOversampling (double sampleRate)
{
    auto allowed = Oversampling::x1;
    for (const auto oversampling : { Oversampling::x2, Oversampling::x4, Oversampling::x8 })
        if (factorOf (oversampling) * sampleRate <= maxInternalRateHz)
            allowed = oversampling;
    return allowed;
}

// The Oversampling a setting plays at sampleRate: the setting, or the cap when it is over it.
inline Oversampling oversamplingInForce (Oversampling setting, double sampleRate)
{
    return std::min (setting, maxOversampling (sampleRate));
}

} // namespace plugkit
