#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>

// Decode Gate1 sessions and presets saved before version 3. Source indices, curve
// points and logarithmic interpolation are part of the old file format.
namespace plugkit::gateSource
{
enum class Source { drums, vocals, guitar, bass };
inline constexpr int sourceCount = 4;

struct Timing
{
    double attackMs, holdMs, releaseMs;
};

inline Timing timingAt (Source source, double character)
{
    struct Knot
    {
        double character;
        Timing time;
    };
    static constexpr Knot drums[] {
        { 0.0, { 0.02, 15.0, 40.0 } },
        { 0.3, { 0.05, 30.0, 80.0 } },
        { 0.5, { 0.05, 40.0, 150.0 } },
        { 0.72, { 0.1, 80.0, 300.0 } },
        { 1.0, { 0.5, 200.0, 800.0 } }
    };
    static constexpr Knot vocals[] {
        { 0.0, { 0.5, 20.0, 100.0 } },
        { 0.4, { 2.0, 50.0, 250.0 } },
        { 0.55, { 2.0, 80.0, 300.0 } },
        { 0.8, { 10.0, 200.0, 500.0 } },
        { 1.0, { 20.0, 400.0, 1200.0 } }
    };
    static constexpr Knot guitar[] {
        { 0.0, { 0.05, 5.0, 20.0 } },
        { 0.25, { 0.1, 10.0, 40.0 } },
        { 0.55, { 0.5, 40.0, 150.0 } },
        { 1.0, { 2.0, 150.0, 500.0 } }
    };
    static constexpr Knot bass[] {
        { 0.0, { 0.2, 15.0, 60.0 } },
        { 0.5, { 1.0, 60.0, 250.0 } },
        { 1.0, { 4.0, 200.0, 800.0 } }
    };
    static constexpr std::span<const Knot> curves[sourceCount] { drums, vocals, guitar, bass };
    const auto curve = curves[static_cast<std::size_t> (source)];
    const auto upper = std::lower_bound (curve.begin() + 1, curve.end(), std::clamp (character, 0.0, 1.0),
                                         [] (const Knot& point, double value) { return point.character < value; });
    const auto& a = *(upper - 1);
    const auto& b = *upper;
    const double share = std::clamp ((character - a.character) / (b.character - a.character), 0.0, 1.0);
    const auto between = [share] (double from, double to) { return from * std::pow (to / from, share); };
    return { between (a.time.attackMs, b.time.attackMs), between (a.time.holdMs, b.time.holdMs),
             between (a.time.releaseMs, b.time.releaseMs) };
}

} // namespace plugkit::gateSource
