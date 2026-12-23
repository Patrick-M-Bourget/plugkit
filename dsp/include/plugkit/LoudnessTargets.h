#pragma once

#include <array>
#include <cstddef>
#include <limits>

namespace plugkit::loudness
{
// The loudness Target the Integrated reading is shown against, and Match aims Gain at. In this order, which never
// changes, so a session stores it. The Engine doesn't read it.
enum class Target
{
    streaming,
    appleMusic,
    podcast,
    broadcast,
    loudMaster,
    off,
};

struct TargetInfo
{
    Target id;
    const char* name;
    const char* shortName;
    double lufs;
};

// Host choice order is persisted. Apple Music and Podcast share a level but keep distinct identities.
inline constexpr std::array<TargetInfo, 6> targets { {
    { Target::streaming, "Streaming", "Strm", -14.0 },
    { Target::appleMusic, "Apple Music", "Apple", -16.0 },
    { Target::podcast, "Podcast", "Pod", -16.0 },
    { Target::broadcast, "Broadcast", "Bcast", -23.0 },
    { Target::loudMaster, "Loud master", "Loud", -9.0 },
    { Target::off, "Off", "", -std::numeric_limits<double>::infinity() },
} };

inline const TargetInfo& infoOf (Target target) { return targets[static_cast<std::size_t> (target)]; }

} // namespace plugkit::loudness
