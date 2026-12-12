#pragma once

// New in plugkit, lifted from comp1's engine/src/Glide.h (comp1 at 754016a), unchanged but for its namespace,
// plugkit::dynamics, which keeps arrivalTolerance from shadowing the Smoother's own parameter of that name: how every
// gliding setting takes a new value: it glides there, or with snap (the settings in force at prepare()) it is there at
// once; and when a glide counts as arrived.

namespace plugkit::dynamics
{

// Close enough for a setting's glide to count as arrived, in whatever units it glides in (dB, ms, log ms, log Hz,
// 1/Ratio, a fraction): far below what can be heard.
inline constexpr double arrivalTolerance = 1.0e-7;

// glide is anything with reset (target), to be there at once, and setTarget (target), to glide there: plugkit's
// Smoother, or a plugin's own fade.
template <typename Glide, typename Target>
void glideTo (Glide& glide, const Target& target, bool snap)
{
    if (snap)
        glide.reset (target);
    else
        glide.setTarget (target);
}

} // namespace plugkit::dynamics
