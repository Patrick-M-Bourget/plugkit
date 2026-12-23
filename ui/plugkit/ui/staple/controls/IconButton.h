#pragma once

// Copied from eq1's plugin/staple/controls/IconButton.h (eq1 at dbb1127); listed in eq1#231.

#include "ButtonHold.h"
#include "../Icons.h"
#include "../Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace staple
{

// Staple's icon button (HANDOFF.md §1.2): one of the kit's icons, centred in a square of 22, 24, 28 or
// 32 px. Hover lights the icon from text3 to text1 (a lit icon, and Off's tint, light up as
// staple::lit does), with no outline. Lit, the icon takes a caller-set colour (a Band's, or text1). A
// local power button uses the accent when active and a neutral ink when inactive. HeaderBypass
// supplies explicit red off colours. Disabled buttons dim to 35 %.
//
// As a toggle it works with ButtonAttachment (setClickingTogglesState). Momentary, it is lit only
// while held, and reports the press and the release (Solo, Detection Audition).
class IconButton : public juce::Button
{
public:
    IconButton (const juce::String& name, Icon icon);

    void setIcon (Icon next) { icon = next; repaint(); }
    Icon getIcon() const { return icon; }
    void setLitColour (juce::Colour colour);
    // The icon's colour at rest, text3 unless set (the Band panel's Bypass rests in text2).
    void setRestColour (juce::Colour colour);
    // The icon's size in px; by default 2/3 of the button's side (16 px in 24).
    void setIconSize (float size);
    // The icon's side as drawn, in px.
    float getIconSide() const;
    // Turns the icon clockwise about its centre (the dynamics chevron, 180° while the section is open).
    void setIconRotation (float radians);
    // While on, Off rather than lit.
    void setOffLook (bool offLook);
    void setMomentary (bool momentary);

    // For auditions driven by buttonDown. Only the focused button receives Space.
    void setSpaceHoldEnabled (bool enabled);
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;
    void visibilityChanged() override;

    // A click latches and a long press lets go on release (Freeze).
    // setMomentary is for press-only controls such as audition.
    void setMomentaryHold (bool shouldHold);
    void cancelMomentaryHold();
    bool hasMomentaryHold() const { return hold.enabled; }
    bool isHeldOn() const { return hold.held; }

    bool isLit() const;
    bool isOff() const;

    std::function<void()> onPress, onRelease; // momentary only

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void enablementChanged() override;

private:
    void setHeld (bool nowHeld);
    void cancelPress();
    struct HoldVisibility;
    std::unique_ptr<juce::ComponentMovementWatcher> auditionVisibility, holdVisibility;
    juce::uint32 spacePressedAt = 0;
    bool spaceHeld = false;

    ButtonHold hold;
    Icon icon;
    juce::Colour litColour = tokens::colour::text1, restColour = tokens::colour::text3;
    float iconSize = 0.0f, iconRotation = 0.0f;
    bool offLook = false, momentary = false, held = false;
};

} // namespace staple
