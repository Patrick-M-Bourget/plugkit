#pragma once

#include "ValueText.h"
#include <algorithm>
#include <cmath>

namespace plugkit::ui
{
// Both Limiter1 views and the isolated Gallery meter use the peak short-term
// reading since restart, whatever the meter happens to be displaying.
struct MatchPlan
{
    enum class State { noTarget, noReading, monitoring, compensated, parallel, aligned, atMinimum, atMaximum, ready };
    State state;
    double loudest = 0.0, gainDb = 0.0;
    bool limited = false;
    bool operator== (const MatchPlan&) const = default;
};

inline MatchPlan planMatch (double target, double loudest, double gainDb, double low = 0.0, double high = 24.0)
{
    using State = MatchPlan::State;
    if (! std::isfinite (target)) return { State::noTarget };
    if (! std::isfinite (loudest)) return { State::noReading };
    const double requested = gainDb + target - loudest;
    const double next = std::clamp (requested, low, high);
    if (juce::exactlyEqual (static_cast<float> (next), static_cast<float> (gainDb)))
    {
        if (requested < low) return { State::atMinimum };
        if (requested > high) return { State::atMaximum };
        return { State::aligned };
    }
    return { State::ready, loudest, next, requested < low || requested > high };
}

inline juce::String matchHelp (const MatchPlan& plan)
{
    using State = MatchPlan::State;
    switch (plan.state)
    {
        case State::noTarget: return "Choose a loudness target first.";
        case State::noReading: return "Play a loud passage first to measure short-term loudness.";
        case State::monitoring: return "Programme measurement is held during Unity, Delta or bypass.";
        case State::compensated: return "Switch off Auto Gain in Output before matching loudness.";
        case State::parallel: return "Set Mix to 100% in Output so Gain affects the entire signal.";
        case State::aligned: return "The loudest short-term reading already meets the target.";
        case State::atMinimum: return "Gain is at its minimum. Lower the input level to reduce loudness.";
        case State::atMaximum: return "Gain is at its maximum. Check the input level.";
        case State::ready:
            return "Loudest short-term " + valueText::lufs (plan.loudest) + ". Set Gain to "
                   + valueText::signedDb (plan.gainDb) + (plan.limited ? " (limit)" : "") + " and restart measurement.";
    }
    return {};
}
} // namespace plugkit::ui
