#pragma once

#include "staple/Help.h"
#include "staple/controls/IconButton.h"

namespace plugkit::ui::detector
{
// Source and filter switches latch. Detector audition lasts only while held.
inline void configureSwitch (staple::IconButton& button, bool latching)
{
    button.setTitle (button.getName());
    button.setClickingTogglesState (latching);
    button.setWantsKeyboardFocus (true);
    button.setLitColour (button.getIcon() == staple::Icon::headphones ? staple::tokens::colour::anSc
                                                                    : staple::tokens::colour::curveMain);
}

inline void configureAudition (staple::IconButton& button, std::function<void (bool)> listen,
                               const juce::String& help = "Hold to hear the detector. Release to return to the mix. With focus, hold Space.")
{
    configureSwitch (button, false);
    button.setSpaceHoldEnabled (true);
    staple::setHelp (button, help, button.getName());
    button.onStateChange = [&button, onListen = std::move (listen)] {
        const bool held = button.getState() == juce::Button::buttonDown;
        if (held == button.getToggleState()) return;
        button.setToggleState (held, juce::dontSendNotification);
        onListen (held);
    };
}
} // namespace plugkit::ui::detector
