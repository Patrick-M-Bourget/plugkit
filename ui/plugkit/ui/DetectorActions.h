#pragma once

#include "staple/Help.h"
#include "staple/controls/IconButton.h"

namespace plugkit::ui::detector
{
// Gate's key switches latch. Audition in the compressor follows mouse or Space
// down, so changing the source while listening never leaves a switch latched.
inline void configureSwitch (staple::IconButton& button, bool latching)
{
    button.setTitle (button.getName());
    button.setClickingTogglesState (latching);
    button.setWantsKeyboardFocus (true);
    button.setLitColour (button.getIcon() == staple::Icon::headphones ? staple::tokens::colour::anSc
                                                                    : staple::tokens::colour::curveMain);
}

inline void configureAudition (staple::IconButton& button, std::function<void (bool)> listen,
                               const juce::String& help = "Hold to hear what the detector hears.")
{
    configureSwitch (button, false);
    staple::setHelp (button, help, button.getName());
    button.onStateChange = [&button, onListen = std::move (listen)] {
        const bool held = button.getState() == juce::Button::buttonDown;
        if (held == button.getToggleState()) return;
        button.setToggleState (held, juce::dontSendNotification);
        onListen (held);
    };
}
} // namespace plugkit::ui::detector
