#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, in gate1's look, lit in a colour of its own as
// delay1's Freeze is.

#include "../Icons.h"
#include "../Tokens.h"

#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// A rounded text button, lit in its colour while on (curveMain unless given): "Sync", "Tap", "Freeze".
//
// Compact (setCompact), it is as tall as a Segmented Switch, its text in the label font in text2 with an optional icon
// before it: a toggle on a display's top bar, beside its View Switch, as a time effect's Freeze is.
class PillButton final : public juce::Button
{
public:
    explicit PillButton (const juce::String& name, juce::Colour lit = tokens::colour::curveMain);
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    int idealWidth() const;
    static constexpr int height = tokens::controls::pillHeight;

    // The compact form, with this icon before its text, or none.
    void setCompact (std::optional<Icon> icon);
    bool isCompact() const { return compact; }
    static constexpr int compactHeight = tokens::controls::switchHeight;

    // Momentary hold, as Pro-R 2's Freeze (off by default; the button must toggle its state on a click): pressed while
    // off, it turns on at once and calls onClick; let go within tokens::controls::momentaryHoldMs it stays on, as a
    // click latches it, and held longer it turns off on release, calling onClick again. Pressed while on, it clicks
    // off as any toggle. Keys and assistive technology click it as before.
    void setMomentaryHold (bool shouldHold) { momentaryHold = shouldHold; }
    bool hasMomentaryHold() const { return momentaryHold; }
    // Whether the press now under way turned the button on and lets go on a long release.
    bool isHeldOn() const { return heldOn; }

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    juce::Colour litColour;
    bool compact = false;
    std::optional<Icon> compactIcon;
    bool momentaryHold = false, heldOn = false;
};

} // namespace staple
