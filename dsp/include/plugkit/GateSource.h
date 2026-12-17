#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace plugkit::gateSource
{
enum class Source
{
    drums,
    vocals,
    guitar,
    bass,
};

inline constexpr int sourceCount = 4;

// Source order is persisted in sessions.

// Gate Attack, Gate Hold and Gate Release, in ms.
struct Timing
{
    double attackMs = 0.0, holdMs = 0.0, releaseMs = 0.0;
};

// A point on a Source's Character path: where it sits (0 Tight, 1 Natural) and the timing there.
struct Knot
{
    double character = 0.0;
    Timing timing;
};

inline constexpr int maxKnots = 5;

// What picking a Source writes, besides the Source itself, and its Character path.
struct SourceSettings
{
    // The path's points, from Character 0 to Character 1, in order; Gate Attack, Gate Hold and Gate Release each move
    // on a log scale between neighbours, and never back the other way.
    std::array<Knot, maxKnots> knots {};
    int knotCount = 0;
    double ratio = 0.0; // infinite for a full gate
    double kneeDb = 0.0;
    double hysteresisDb = 0.0;
    bool keyHighPassOn = false;
    double keyHighPassHz = 100.0;
    bool keyLowPassOn = false;
    double keyLowPassHz = 10000.0;
};

namespace detail
{
constexpr double inf = std::numeric_limits<double>::infinity();

// Each path runs through its Factory Presets (presets/factory), at the Character each Preset saves:
// Drums: Kick at 0.3, Snare at 0.5 (a new gate1 starts there), Toms at 0.72.
// Vocals: Expander at 0.4, Spoken Voice at 0.55, Duck Under Voice at 0.8.
// Guitar: High Gain at 0.25, Noise at 0.55. Bass: Noise at 0.5.
// The ends reach past the Presets either way: Tight snappier than any, Natural smoother.
// Vocals expand gently with a soft knee and a key High-Pass under the voice; Guitar and Bass close fully with more
// Hysteresis, against the chatter of a decaying note, Guitar's key High-Pass under the guitar and Bass's key Low-Pass
// over it (the factory noise gates' choices).
inline constexpr std::array<SourceSettings, sourceCount> all { {
    { { { { 0.0, { 0.02, 15.0, 40.0 } },
          { 0.3, { 0.05, 30.0, 80.0 } },
          { 0.5, { 0.05, 40.0, 150.0 } },
          { 0.72, { 0.1, 80.0, 300.0 } },
          { 1.0, { 0.5, 200.0, 800.0 } } } },
      5, inf, 0.0, 6.0, false, 100.0, false, 10000.0 },
    { { { { 0.0, { 0.5, 20.0, 100.0 } },
          { 0.4, { 2.0, 50.0, 250.0 } },
          { 0.55, { 2.0, 80.0, 300.0 } },
          { 0.8, { 10.0, 200.0, 500.0 } },
          { 1.0, { 20.0, 400.0, 1200.0 } } } },
      5, 2.0, 6.0, 6.0, true, 100.0, false, 10000.0 },
    { { { { 0.0, { 0.05, 5.0, 20.0 } },
          { 0.25, { 0.1, 10.0, 40.0 } },
          { 0.55, { 0.5, 40.0, 150.0 } },
          { 1.0, { 2.0, 150.0, 500.0 } } } },
      4, inf, 0.0, 8.0, true, 80.0, false, 10000.0 },
    { { { { 0.0, { 0.2, 15.0, 60.0 } },
          { 0.5, { 1.0, 60.0, 250.0 } },
          { 1.0, { 4.0, 200.0, 800.0 } } } },
      3, inf, 0.0, 8.0, false, 100.0, true, 1500.0 },
} };

inline double between (double from, double to, double share) { return from * std::pow (to / from, share); }

} // namespace detail

inline const SourceSettings& settingsOf (Source source) { return detail::all[static_cast<std::size_t> (source)]; }

inline Timing timingAt (Source source, double character)
{
    const auto& s = settingsOf (source);
    const double c = std::clamp (character, 0.0, 1.0);
    int upper = 1;
    while (upper < s.knotCount - 1 && s.knots[static_cast<std::size_t> (upper)].character < c)
        ++upper;
    const auto& a = s.knots[static_cast<std::size_t> (upper - 1)];
    const auto& b = s.knots[static_cast<std::size_t> (upper)];
    const double share = std::clamp ((c - a.character) / (b.character - a.character), 0.0, 1.0);
    return { detail::between (a.timing.attackMs, b.timing.attackMs, share), detail::between (a.timing.holdMs, b.timing.holdMs, share),
             detail::between (a.timing.releaseMs, b.timing.releaseMs, share) };
}

} // namespace plugkit::gateSource
