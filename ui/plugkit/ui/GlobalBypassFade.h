#pragma once

// New in plugkit, lifted from comp1's plugin/GlobalBypassFade.h: it reads Global Bypass's raw parameter value, which
// the plugin passes, in place of comp1's parameter ID.

#include "plugkit/ui/staple/Tokens.h"

#include <atomic>

namespace juce { class Component; }

namespace plugkit::ui
{

// Global Bypass as a display shows it (docs/adr/0003-global-bypass-dims-never-hides.md): how far into Global Bypass it
// draws, 0 to 1, gliding over globalBypassFadeMs as Global Bypass switches. A display steps it on the editor's tick
// (step) and draws what shows the plugin's work at dim() of its alpha; what shows the signal itself stays. Made under
// Global Bypass, as an editor opened under it is, it starts at 1, with no fade.
class GlobalBypassFade
{
public:
    // Meter and graph painters can follow the host editor without including the editor shell.
    // An unhosted control (such as a catalogue study) stays active.
    static float signalActivity (const juce::Component& child);
    template <typename Paint>
    static void paintSignal (const juce::Component& child, juce::Graphics& g, Paint&& draw)
    {
        const float alpha = signalActivity (child);
        if (alpha <= 0.0f) return;
        if (alpha < 1.0f) g.beginTransparencyLayer (alpha);
        draw();
        if (alpha < 1.0f) g.endTransparencyLayer();
    }

    // Under Global Bypass, the share of their own alphas what shows the plugin's work keeps.
    static constexpr float scale = staple::tokens::motion::globalBypassScale;

    // globalBypass: the Global Bypass parameter's raw value (AudioProcessorValueTreeState::getRawParameterValue), on
    // from 0.5. It must outlive the fade.
    explicit GlobalBypassFade (const std::atomic<float>& globalBypass);

    // How far into Global Bypass it shows, 0 to 1.
    float value() const { return fade; }
    // The fade from `from` after seconds, toward 1 while Global Bypass is on and 0 while it is off: each tick's step,
    // a whole fade taking globalBypassFadeMs.
    static float after (float from, bool on, double seconds);
    // Moves the fade toward Global Bypass by seconds' share of the fade time: whether it moved.
    bool step (double seconds);
    // Whether it is still on its way to Global Bypass.
    bool isMoving() const;
    // alpha, dimmed toward scale of itself as the fade goes to 1.
    float dim (float alpha) const { return alpha + (alpha * scale - alpha) * fade; }

private:
    bool isOn() const;

    const std::atomic<float>& globalBypass;
    float fade = 0.0f;
};

} // namespace plugkit::ui
