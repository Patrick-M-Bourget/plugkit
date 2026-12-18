#pragma once

#include "../Tokens.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{
// Shared mouse gesture for an existing toggle. A quick press latches it,
// a long press only holds it, and a click while latched turns it off.
// Keyboard and accessibility clicks keep the button's normal behaviour.
struct ButtonHold
{
    bool enabled = false, held = false;

    bool begin (juce::Button& button, const juce::MouseEvent& e)
    {
        if (! enabled || ! button.getClickingTogglesState() || button.getToggleState()
            || ! button.isEnabled() || ! e.mods.isLeftButtonDown())
            return false;
        held = true;
        button.setState (juce::Button::buttonDown);
        button.setToggleState (true, juce::sendNotification);
        return true;
    }

    bool finish (juce::Button& button, const juce::MouseEvent& e)
    {
        if (! held) return false;
        held = false;
        button.setState (button.isMouseOver() ? juce::Button::buttonOver : juce::Button::buttonNormal);
        if (e.getLengthOfMousePress() >= tokens::controls::momentaryHoldMs)
            button.setToggleState (false, juce::sendNotification);
        return true;
    }
};
} // namespace staple
