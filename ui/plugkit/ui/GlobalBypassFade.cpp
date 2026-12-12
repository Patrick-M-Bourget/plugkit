// New in plugkit, lifted from comp1's plugin/GlobalBypassFade.cpp: see GlobalBypassFade.h.

#include "plugkit/ui/GlobalBypassFade.h"

#include <juce_core/juce_core.h>

namespace plugkit::ui
{

GlobalBypassFade::GlobalBypassFade (const std::atomic<float>& globalBypassValue)
    : globalBypass (globalBypassValue)
{
    fade = isOn() ? 1.0f : 0.0f;
}

bool GlobalBypassFade::isOn() const { return globalBypass.load (std::memory_order_relaxed) >= 0.5f; }

float GlobalBypassFade::after (float from, bool on, double seconds)
{
    const float step = static_cast<float> (seconds * 1000.0) / static_cast<float> (staple::tokens::motion::globalBypassFadeMs);
    return juce::jlimit (from - step, from + step, on ? 1.0f : 0.0f);
}

bool GlobalBypassFade::step (double seconds)
{
    const float moved = after (fade, isOn(), seconds);
    const bool changed = ! juce::exactlyEqual (moved, fade);
    fade = moved;
    return changed;
}

bool GlobalBypassFade::isMoving() const { return ! juce::exactlyEqual (fade, isOn() ? 1.0f : 0.0f); }

} // namespace plugkit::ui
