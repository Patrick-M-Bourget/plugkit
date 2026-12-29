#pragma once

#include "TimeEffectView.h"
#include "DetectorActions.h"
#include "staple/controls/ControlStrip.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/SectionTab.h"
#include "staple/controls/Wheel.h"
#include "staple/controls/ParameterRing.h"
#include <algorithm>
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/Knob.h"
#include "staple/controls/ParseValue.h"

namespace plugkit::ui::timeEffect
{

enum class Target { delay, preDelay, gateHold };

// Keep the requested note intact. Only the effective delay changes with host tempo.
inline void showTimeHelp (staple::Knob& dial, const char* hint, bool limited, double maximumSeconds, double syncedSeconds = 0.0)
{
    const auto text = limited ? "Limited to " + valueText::time (maximumSeconds * 1000.0)
                                    + " at this tempo. "
                                    + (syncedSeconds > 0.0 ? "The note lasts " + valueText::time (syncedSeconds * 1000.0) + ". " : juce::String())
                                    + "Choose a shorter note or turn off Sync."
                              : syncedSeconds > 0.0 ? valueText::time (syncedSeconds * 1000.0) + " at this tempo. " + hint
                                                    : juce::String (hint);
    staple::setLiveHelp (dial, text, dial.getName());
}

inline void bindKeyListen (staple::IconButton& button, std::function<void (bool)> listen)
{
    button.setName ("Key Listen");
    button.setIcon (staple::Icon::headphones);
    detector::configureAudition (button, std::move (listen),
        "Hold to hear the selected Duck and Gate key. Release to return to the mix. With focus, hold Space.");
}

// The headphones and the output meter must reflect the same processor request.
template <class Processor>
inline bool updateKeyListen (staple::IconButton& button, Processor& processor, bool bypassed, bool external)
{
    const bool missing = external && ! processor.sidechainConnected();
    if (! detector::updateAuditionAvailability (button, bypassed, missing))
        processor.setKeyListen (false);
    const bool listening = processor.keyListen();
    detector::showAudition (button, listening);
    return listening;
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
    // An externally released hold still owns the original input until release.
    if (! frozen && button.isHeldOn() && button.isDown())
        button.setState (juce::Button::buttonNormal);
    if (button.getToggleState() != frozen)
    {
        // Processor and linked-study updates must refresh help without sending a click back.
        button.setToggleState (frozen, juce::dontSendNotification);
        if (button.onStateChange) button.onStateChange();
    }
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

// Shared seven-control strip. Return the left column separately because Pre-delay
// switches parameters in sync mode and Pitch owns two corner actions.
inline juce::Rectangle<int> stripBounds (juce::Rectangle<int> area, const staple::LabelledKnob& tone, float wheel)
{
    return staple::ControlStrip::bounds (area, staple::SectionTab::idealHeight() + 4 + tone.idealHeight() + 12, wheel);
}

inline juce::Rectangle<int> layOutStrip (staple::ControlStrip& strip, staple::Wheel& wheel,
                                         staple::LabelledKnob& left, staple::LabelledKnob& innerLeft,
                                         staple::LabelledKnob& tone, staple::LabelledKnob& character,
                                         staple::LabelledKnob& width, staple::ParameterRing& lowCut,
                                         staple::ParameterRing& duck, staple::SectionTab& gate)
{
    namespace spacing = staple::tokens::strip;
    using Dial = staple::LabelledKnob;
    const auto bounds = strip.getBounds();
    const int centre = bounds.getCentreX(), names = bounds.getBottom() - 12 - Dial::labelHeight;
    const auto diameter = wheel.knob().getDiameter();
    strip.setBulge (static_cast<float> (centre - bounds.getX()), diameter);
    wheel.setBounds (centre - wheel.idealWidth() / 2, names - wheel.labelTop(), wheel.idealWidth(), wheel.idealHeight());

    constexpr int inner = spacing::mediumToWheel;
    constexpr int outer = inner + spacing::toMedium + 2 * spacing::smallPitch;
    const double fit = std::clamp ((bounds.getWidth() * 0.5 - staple::tokens::layout::gap)
                                    / (outer + static_cast<double> (staple::tokens::knob::refined::small)), 0.0, 1.0);
    const auto at = [=] (int offset) { return centre + juce::roundToInt (offset * fit); };
    const int column = juce::roundToInt (spacing::smallPitch * fit);
    const int small = names - Dial::gap - width.knob().getIdealSize() / 2;
    const int medium = names - Dial::gap - tone.knob().getIdealSize() / 2;
    const auto place = [&] (Dial& dial, int offset, int y) {
        const int w = std::max (column, dial.knob().getIdealSize());
        dial.alignInColumn ({ at (offset) - w / 2, 0, w, 0 }, y, names);
    };
    constexpr int flank = (outer + inner) / 2;
    place (left, -flank, small);
    place (innerLeft, -inner, medium);
    place (tone, inner, medium);
    place (character, flank, small);
    place (width, outer, small);
    lowCut.setBounds (tone.knob().getBounds() + tone.getPosition());
    duck.setBounds (width.knob().getBounds() + width.getPosition());
    const int w = gate.idealWidth();
    gate.setBounds (std::min (at (outer) - w / 2, bounds.getRight() - staple::tokens::layout::gap - w),
                    staple::ControlStrip::displayBottom (bounds, diameter) + 4, w, gate.idealHeight());
    return { at (-outer) - column / 2, small, column, names - small };
}

} // namespace plugkit::ui::timeEffect
