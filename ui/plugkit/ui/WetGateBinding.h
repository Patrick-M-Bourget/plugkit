#pragma once

#include "EditHistory.h"
#include "FooterReadout.h"
#include "PopoverSlider.h"
#include "TimeEffectActions.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/ChoiceChip.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/ParseValue.h"
#include "staple/controls/SlideOutPanel.h"
#include "staple/controls/SectionTab.h"

#include <functional>
#include <utility>

namespace plugkit::ui
{

// Parameter wiring for the existing Duck & Gate slide-out. The caller owns the controls and
// the key meter feed. Destroy this binding before the controls and their parameters.
class WetGateBinding final
{
public:
    // The opener and its chevron share a help target. Only Reverb has a separate
    // section bypass, with Duck on the Mix ring rather than inside the card.
    static void attachTab (staple::SectionTab& tab, staple::SlideOutPanel& panel, TimeEffectView& display,
                           std::function<void (bool)> onOpen = {})
    {
        tab.setOpener (std::move (onOpen));
        const auto* help = tab.powerButton() != nullptr
            ? "Opens Duck and the Gate. Adjust Duck here or on the Mix ring. Tab power bypasses both."
            : "Opens Duck and the Gate. Adjust Duck here. The Mix ring sets Width.";
        staple::setHelp (tab.face(), help, "Duck & Gate");
        staple::setHelp (*tab.openButton(), help, "Duck & Gate");
        if (auto* power = tab.powerButton())
            staple::setHelp (*power, "Bypass Duck and Gate. Switch back on here to edit both.", "Duck & Gate Bypass");
        tab.setCard (panel, tab, [&display] { return display.duckGateArea(); });
    }

    static void attachTab (staple::SectionTab& tab, staple::SlideOutPanel& panel, std::function<juce::Rectangle<int>()> area)
    {
        tab.setOpener (nullptr);
        tab.face().setTitle ("Gate controls");
        for (auto* button : { &tab.face(), static_cast<juce::Button*> (tab.openButton()) })
            staple::setHelp (*button, "Adjust Gate threshold, range, timing and position.", "Gate");
        tab.setCard (panel, tab, std::move (area));
    }

    struct Parameters
    {
        juce::RangedAudioParameter &gate, &threshold, &release;
        juce::RangedAudioParameter* duck = nullptr; // Delay: Duck and Release side by side
        juce::RangedAudioParameter* automatic = nullptr; // Reverb: Release with Hold on the ring
        juce::RangedAudioParameter* attack = nullptr; // Compressor: Attack and Release, with Hold on its ring
    };

    WetGateBinding (staple::SlideOutPanel& panel, staple::IconButton& power, Parameters params,
                    EditHistory& history, juce::Component* clear = nullptr)
        : card (panel), controls (params), release ((params.duck || params.attack) ? panel.secondKnob() : panel.firstKnob()),
          gateChanges (params.gate, [this] (float) { refresh(); })
    {
        namespace colour = staple::tokens::colour;
        power.setTitle ("Gate");
        power.setClickingTogglesState (true);
        power.setLitColour (colour::curveMain);
        staple::setHelp (power, params.attack ? "Enable Gate to adjust threshold, range and timing."
                                              : "Enable Gate to adjust threshold and timing. Duck works independently.", "Gate");
        gateButton = std::make_unique<juce::ButtonParameterAttachment> (params.gate, power);
        card.setIcons (clear, &power);
        card.setAccentColour (colour::dynRange);

        auto& fader = card.threshold();
        if (params.automatic)
        {
            fader.setAuto ("Auto", "A");
            automaticChanges = std::make_unique<juce::ParameterAttachment> (*params.automatic, [this] (float) { refresh(); });
        }
        fader.setName (params.threshold.getName (64));
        fader.setTitle (fader.getName());
        staple::setHelp (fader, params.attack ? "Set the level below which the gate closes. The bar shows the input peak."
                                                : params.automatic ? "The bar shows the key. Drag to Auto to follow the key and derive Release from Hold."
                                               : "Stops the echoes when the key falls under this. The bar is the key's level.",
                         "Gate Threshold");
        threshold = std::make_unique<staple::ThresholdAttachment> (fader, params.threshold, params.automatic, &history);

        if (params.duck)
        {
            auto& dial = card.firstKnob();
            duckDial = bindDial (dial, *params.duck, staple::Icon::duck, "Turns the echoes down while you play, and back up in the gaps. Listens to the Key.");
            dial.textFromValueFunction = [] (double v) { return valueText::percent (v); };
            staple::useUnitEntry (dial, "%");
        }
        if (params.attack)
        {
            auto& dial = card.firstKnob();
            attackDial = bindDial (dial, *params.attack, staple::Icon::attack, "How fast the gate opens.");
            dial.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
            staple::useUnitEntry (dial, "ms");
        }
        releaseDial = bindDial (release, params.release, staple::Icon::release, "How fast the gate closes once the key stops.");
        release.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
        staple::useUnitEntry (release, "ms");
        refresh();
    }

    // Section bypass belongs to Reverb only. Keep the opener, power switch and
    // Mix face live. Gate and Auto still update their local flags under the
    // disabled card so restoring the section honours automation and preset edits.
    void bindSectionBypass (juce::RangedAudioParameter& bypass, staple::ParameterRing& duck,
                            juce::RangedAudioParameter& amount)
    {
        // The existing one-ring card has a free row under Key. Share the Mix
        // ring's host parameter, including automation, reset and undo.
        namespace layout = staple::tokens::slideOut;
        duckValue = std::make_unique<FooterReadout> ("Duck amount", "Duck", "");
        auto& value = duckValue->setting();
        duckAttachment = std::make_unique<juce::SliderParameterAttachment> (amount, value);
        duckValue->makeDraggable ("Duck amount", "Drag to lower the reverb under the key. The Mix ring adjusts the same amount.");
        value.setArrowSteps (1.0, 0.1);
        value.onValueChange = [this] {
            duckValue->setButtonText ("Duck " + valueText::percent (duckValue->setting().getValue()));
        };
        value.onValueChange();
        card.addAndMakeVisible (*duckValue);
        duckValue->setBounds (layout::paddingX + layout::faderWidth + layout::gap,
                              layout::height - layout::paddingY - layout::icon, layout::columnWidth, layout::icon);
        sectionChanges = std::make_unique<juce::ParameterAttachment> (bypass, [this, &duck] (float value) {
            const bool enabled = value < 0.5f;
            card.setEnabled (enabled);
            duck.setEnabled (enabled);
        });
        sectionChanges->sendInitialUpdate();
    }

    void bindDynamics (staple::ParameterRing& hold, PopoverSlider& range, juce::RangedAudioParameter& rangeParameter,
                       staple::ChoiceChip& position, staple::IconButton& power)
    {
        hold.setStyle (staple::ParameterRing::Style::hairline);
        hold.setHasFocusOutline (true);
        range.setHasFocusOutline (true);
        hold.setColour (staple::tokens::colour::dynRange);
        hold.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
        hold.spokenValue = hold.textFromValueFunction;
        holdTime = &hold;
        rangeControl = &range;
        rangeDial = std::make_unique<juce::SliderParameterAttachment> (rangeParameter, range);
        range.describe (rangeParameter);
        range.setArrowSteps (1, 0.1);
        range.readout = [] (double db) { return PopoverSlider::Readout { "Range", {}, juce::String (db, 1) + " dB" }; };
        staple::setHelp (hold, "How long the gate stays open before closing.", "Gate Hold");
        staple::setHelp (range, "How far the gate turns down the signal.", "Gate Range");
        staple::setHelp (position, "Place the gate before or after compression.", "Gate Position");
        card.setIcons (&position, &power);
        card.setMiddle (&range);
        card.addSecondRing (hold, PopoverSlider::height, position.widestIdealWidth());
        refresh();
    }

    enum class KeyFeed { host, simulated };

    // The caller binds the chip to its own parameter and undo history. The selected key
    // also drives the threshold meter, even when the Gate is off and only Duck is in use.
    static void configureKey (staple::SlideOutPanel& panel, staple::ChoiceChip& key, std::function<double()> readLevel,
                              KeyFeed feed = KeyFeed::host)
    {
        panel.threshold().readLevel = std::move (readLevel);
        panel.setMiddle (&key);
        staple::setHelp (key, feed == KeyFeed::host ? "What Duck and the Gate listen to: your input, or a sidechain from your DAW."
                                                    : "Trigger Duck and Gate from the input or a simulated offbeat sidechain.",
                         "Key Source");
    }

    void bindHold (staple::ParameterRing& time, staple::ParameterRing& notes, staple::IconButton& sync,
                   juce::RangedAudioParameter& syncParameter, juce::RangedAudioParameter& noteParameter)
    {
        for (auto* ring : { &time, &notes })
        {
            ring->setStyle (staple::ParameterRing::Style::hairline);
            ring->setColour (staple::tokens::colour::dynRange);
        }
        time.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
        time.spokenValue = time.textFromValueFunction;
        notes.textFromValueFunction = [&noteParameter] (double index) {
            return noteParameter.getText (noteParameter.convertTo0to1 (static_cast<float> (index)), 64);
        };
        notes.spokenValue = notes.textFromValueFunction;
        staple::useNoteEntry (notes, noteParameter.getNumSteps());
        staple::setHelp (time, "Set how long the gate stays open before release begins.", "Gate Hold");
        staple::setHelp (notes, "Set Hold in beats, up to one second.", "Gate Hold");
        syncButton = timeEffect::bindSync (sync, syncParameter, timeEffect::Target::gateHold);
        card.setKnobIcon (&sync);
        holdTime = &time;
        holdNotes = &notes;
        holdSync = &sync;
        syncChanges = std::make_unique<juce::ParameterAttachment> (syncParameter, [this, &time, &notes] (float value) {
            auto& active = value > 0.5f ? notes : time;
            if (active.getParentComponent() != &card)
            {
                (value > 0.5f ? holdTime : holdNotes)->setVisible (false);
                // setStyle also routes the knob’s pointer and readout to this ring.
                active.setStyle (staple::ParameterRing::Style::hairline);
                card.addRing (active);
            }
        });
        syncChanges->sendInitialUpdate();
        refresh();
    }

private:
    static std::unique_ptr<juce::SliderParameterAttachment> bindDial (staple::Knob& dial, juce::RangedAudioParameter& parameter,
                                                                      staple::Icon glyph, const juce::String& help)
    {
        dial.setBipolar (false);
        dial.setLook (staple::Knob::Look::refined);
        dial.setGlyph (glyph);
        dial.setName (parameter.getName (64));
        dial.setTitle (dial.getName());
        staple::setHelp (dial, help, dial.getName());
        return std::make_unique<juce::SliderParameterAttachment> (parameter, dial);
    }

    void refresh()
    {
        const bool enabled = controls.gate.getValue() >= 0.5f;
        card.threshold().setEnabled (enabled);
        if (controls.attack) card.firstKnob().setEnabled (enabled);
        if (rangeControl) rangeControl->setEnabled (enabled);
        release.setEnabled (enabled && (! controls.automatic || controls.automatic->getValue() < 0.5f));
        for (auto* control : { holdTime, holdNotes, holdSync })
            if (control != nullptr) control->setEnabled (enabled);
    }

    staple::SlideOutPanel& card;
    Parameters controls;
    PopoverSlider* rangeControl = nullptr;
    staple::Knob& release;
    juce::Component *holdTime = nullptr, *holdNotes = nullptr, *holdSync = nullptr;
    std::unique_ptr<FooterReadout> duckValue;
    std::unique_ptr<juce::SliderParameterAttachment> duckAttachment;
    std::unique_ptr<juce::ButtonParameterAttachment> gateButton, syncButton;
    std::unique_ptr<staple::ThresholdAttachment> threshold;
    std::unique_ptr<juce::SliderParameterAttachment> releaseDial, duckDial, attackDial, rangeDial;
    juce::ParameterAttachment gateChanges;
    std::unique_ptr<juce::ParameterAttachment> automaticChanges, syncChanges, sectionChanges;
};

} // namespace plugkit::ui
