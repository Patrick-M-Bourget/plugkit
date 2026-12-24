#pragma once

#include <array>
#include <cstddef>
#include <limits>

namespace plugkit::loudness
{
// The reference affects display only. Existing session indices must stay in order.
enum class Target
{
    streaming,
    appleMusic,
    podcast,
    broadcast,
    loudMaster,
    off,
    custom,
};

inline constexpr float minCustomLufs = -36.0f, maxCustomLufs = -5.0f, customLufsStep = 0.1f, defaultCustomLufs = -14.0f;

struct TargetInfo
{
    Target id;
    const char* name;
    double lufs;
};

inline constexpr std::array<TargetInfo, 7> targets { {
    { Target::streaming, "Streaming", -14.0 },
    { Target::appleMusic, "Apple Music", -16.0 },
    { Target::podcast, "Podcast", -16.0 },
    { Target::broadcast, "Broadcast", -23.0 },
    { Target::loudMaster, "Loud master", -9.0 },
    { Target::off, "Off", -std::numeric_limits<double>::infinity() },
    { Target::custom, "Custom", defaultCustomLufs },
} };

inline const TargetInfo& infoOf (Target target) { return targets[static_cast<std::size_t> (target)]; }

inline double targetLufs (Target target, double customLufs)
{
    return target == Target::custom ? customLufs : infoOf (target).lufs;
}

} // namespace plugkit::loudness
