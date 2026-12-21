#pragma once

#include "TimeEffectView.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/Knob.h"
#include "staple/controls/ParseValue.h"

namespace plugkit::ui::timeEffect
{

enum class Target { delay, preDelay, gateHold };

// Keep the requested note intact. Only the effective delay changes with host tempo.
inline void showTimeHelp (staple::Knob& dial, const char* hint, bool limited, double maximumSeconds)
{
    const auto text = limited ? "Limited to " + valueText::time (maximumSeconds * 1000.0)
                                    + " at this tempo. Choose a shorter note or turn off Sync."
                              : juce::String (hint);
    staple::setHelp (dial, text, dial.getName());
}

inline void configureSync (staple::IconButton& button)
{
    button.setIcon (staple::Icon::note);
    button.setClickingTogglesState (true);
    button.setLitColour (staple::tokens::colour::curveMain);
}

// Sync is an automatable parameter. Freeze is an action that ends on preset load.
inline std::unique_ptr<juce::ButtonParameterAttachment> bindSync (staple::IconButton& button,
                                                                  juce::RangedAudioParameter& parameter, Target target)
{
    const auto title = target == Target::delay ? "Sync" : target == Target::preDelay ? "Pre-delay Sync" : "Gate Hold Sync";
    const auto help = target == Target::delay ? "Locks Time to the beat. Switch off to return to milliseconds."
                      : target == Target::preDelay ? "Switch Pre-delay between milliseconds and note lengths at the host tempo."
                                                   : "Switch Hold between milliseconds and note lengths.";
    configureSync (button);
    button.setTitle (title);
    staple::setHelp (button, help, title);
    return std::make_unique<juce::ButtonParameterAttachment> (parameter, button);
}

inline void showFreeze (staple::IconButton& button, bool frozen)
{
    if (button.getToggleState() != frozen)
        button.setToggleState (frozen, juce::dontSendNotification);
}

inline void bindFreeze (staple::IconButton& button, const juce::String& help, bool frozen, std::function<void (bool)> write)
{
    TimeEffectView::configureFreeze (button, help);
    showFreeze (button, frozen);
    button.onClick = [&button, apply = std::move (write)] { apply (button.getToggleState()); };
}

// Keep the visible knob, its keyboard focus and its label when the time source changes.
inline void configureTime (staple::Knob& dial, juce::RangedAudioParameter& parameter, bool synced, bool numeric)
{
    dial.setName (parameter.getName (64));
    dial.setTitle (dial.getName());
    dial.textFromValueFunction = [synced, &parameter] (double value) {
        return synced ? parameter.getText (parameter.convertTo0to1 (static_cast<float> (value)), 64)
                      : valueText::time (value);
    };
    if (numeric) dial.setNumericFace (dial.textFromValueFunction);
    if (synced) staple::useNoteEntry (dial, parameter.getNumSteps());
    else staple::useUnitEntry (dial, "ms");
}

} // namespace plugkit::ui::timeEffect
