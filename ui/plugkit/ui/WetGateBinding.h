#pragma once

#include "EditHistory.h"
#include "staple/Fonts.h"
#include "staple/controls/LabelledKnob.h"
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
    static constexpr const char* widthCaption = "Width / Duck";

    static staple::ChoiceChip::Config keyConfig()
    {
        const auto name = [] (int index) { return juce::String (index == 0 ? "Internal" : "External"); };
        return { .text = name, .item = name };
    }

    static void configureWidth (staple::LabelledKnob& width, staple::ParameterRing& duck)
    {
        width.setLook (staple::Knob::Look::refined, staple::Icon::width);
        width.setHint ("Set the wet stereo width. Turn the outer Duck ring to make space for the key.");
        staple::setHelp (width.knob(), width.hintText(), "Width");
        staple::useUnitEntry (width.knob(), "%");
        duck.setStyle (staple::ParameterRing::Style::hairline);
        duck.setColour (staple::tokens::colour::dynRange);
        duck.textFromValueFunction = [] (double v) { return valueText::percent (v); };
        duck.spokenValue = duck.textFromValueFunction;
        staple::useUnitEntry (duck, "%");
        duck.setArrowSteps (1.0, 0.1);
        staple::setHelp (duck, "Lower the wet sound while the key plays. The bright arc follows reduction. Double-click for Off.", "Duck");
    }

    static void attachTab (staple::SectionTab& tab, staple::SlideOutPanel& panel, TimeEffectView& display,
                           std::function<void (bool)> onOpen = {})
    {
        tab.setOpener (std::move (onOpen));
        tab.face().setTitle ("Gate controls");
        for (auto* button : { &tab.face(), static_cast<juce::Button*> (tab.openButton()) })
            staple::setHelp (*button, "Open the wet gate to set threshold and timing. Duck is on the Width ring.", "Gate");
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
        : card (panel), controls (params), gatePower (power), edits (history), release ((params.duck || params.attack) ? panel.secondKnob() : panel.firstKnob()),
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
            autoButton = std::make_unique<staple::IconButton> ("Auto Gate", staple::Icon::automatic);
            autoButton->setTitle ("Auto Gate");
            autoButton->setClickingTogglesState (true);
            autoButton->setLitColour (colour::curveMain);
            staple::setHelp (*autoButton, "Follow the key automatically. Set duration with Hold. Turn off for manual Threshold and Release.", "Auto Gate");
            autoToggle = std::make_unique<juce::ButtonParameterAttachment> (*params.automatic, *autoButton);
            card.setIcons (autoButton.get(), &power);
            automaticChanges = std::make_unique<juce::ParameterAttachment> (*params.automatic, [this] (float) { refresh(); });
        }
        fader.setName (params.threshold.getName (64));
        fader.setTitle (fader.getName());
        staple::setHelp (fader, params.attack ? "Set the level below which the gate closes. The bar shows the input peak."
                                                : params.automatic ? "The bar shows the key. Set the closing threshold manually or use A for automatic timing."
                                               : "Stops the echoes when the key falls under this. The bar is the key's level.",
                         "Gate Threshold");
        threshold = std::make_unique<staple::ThresholdAttachment> (fader, params.threshold, nullptr, &history);

        if (! params.attack && ! params.duck)
        {
            gateStatus = std::make_unique<juce::Label>();
            gateStatus->setAccessible (false);
            gateStatus->setInterceptsMouseClicks (false, false);
            gateStatus->setFont (staple::readoutValueFont());
            gateStatus->setJustificationType (juce::Justification::centred);
            gateStatus->setBorderSize ({});
            card.setMiddle (gateStatus.get());
            thresholdChanges = std::make_unique<juce::ParameterAttachment> (params.threshold, [this] (float) { refresh(); });
        }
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

    // Older Reverb sessions can automate a combined bypass. Offer a way back
    // without introducing a second power switch or changing the saved Gate state.
    void bindSectionBypass (juce::RangedAudioParameter& bypass, staple::ParameterRing& duck,
                            juce::RangedAudioParameter&)
    {
        gateButton.reset();
        gatePower.onClick = [this, &bypass] {
            if (bypass.getValue() >= 0.5f)
                edits.setAsOneEdit ({ { &bypass, 0.0f } });
            else
                edits.setAsOneEdit ({ { &controls.gate, gatePower.getToggleState() ? 1.0f : 0.0f } });
        };
        sectionChanges = std::make_unique<juce::ParameterAttachment> (bypass, [this, &duck] (float value) {
            suspended = value >= 0.5f;
            duck.setEnabled (! suspended);
            gatePower.setTitle (suspended ? "Restore Duck and Gate" : "Gate");
            gatePower.setName (gatePower.getTitle());
            staple::setHelp (gatePower, suspended ? "Restore the saved Duck and Gate settings." : "Enable the wet gate. Duck works independently.", gatePower.getTitle());
            staple::setHelp (duck, suspended ? "Open Gate and press power to restore Duck and Gate." : "Lower the wet sound while the key plays. The bright arc follows reduction. Double-click for Off.", "Duck");
            refresh();
        });
        sectionChanges->sendInitialUpdate();
    }

    ~WetGateBinding()
    {
        if (sectionChanges) gatePower.onClick = nullptr;
        if (gateStatus) card.setMiddle (nullptr);
        if (autoButton) card.setIcons (nullptr, &gatePower);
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

    static void helpKey (staple::ChoiceChip& key, KeyFeed feed = KeyFeed::host)
    {
        staple::setHelp (key, feed == KeyFeed::host ? "Trigger Duck and Gate from this track or a sidechain. No bus? Enable the sidechain in your DAW."
                                                    : "Trigger Duck and Gate from this input or a simulated external sidechain.", "Key");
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
        const bool enabled = ! suspended && controls.gate.getValue() >= 0.5f;
        const bool automatic = controls.automatic && controls.automatic->getValue() >= 0.5f;
        if (gateStatus)
        {
            const auto db = controls.threshold.convertFrom0to1 (controls.threshold.getValue());
            gateStatus->setText (suspended ? "Restore" : ! enabled ? "Gate off" : automatic ? "Auto" : valueText::signedDb (db),
                                 juce::dontSendNotification);
            gateStatus->setColour (juce::Label::textColourId, enabled ? staple::tokens::colour::text1 : staple::tokens::colour::text2);
        }
        if (sectionChanges) gatePower.setToggleState (enabled, juce::dontSendNotification);
        if (autoButton) autoButton->setEnabled (enabled);
        card.threshold().setEnabled (enabled && ! automatic);
        if (controls.attack) card.firstKnob().setEnabled (enabled);
        if (rangeControl) rangeControl->setEnabled (enabled);
        release.setEnabled (enabled && ! automatic);
        for (auto* control : { holdTime, holdNotes, holdSync })
            if (control != nullptr) control->setEnabled (enabled);
    }

    staple::SlideOutPanel& card;
    Parameters controls;
    staple::IconButton& gatePower;
    EditHistory& edits;
    bool suspended = false;
    PopoverSlider* rangeControl = nullptr;
    staple::Knob& release;
    juce::Component *holdTime = nullptr, *holdNotes = nullptr, *holdSync = nullptr;
    std::unique_ptr<juce::Label> gateStatus;
    std::unique_ptr<juce::ParameterAttachment> thresholdChanges;
    std::unique_ptr<staple::IconButton> autoButton;
    std::unique_ptr<juce::ButtonParameterAttachment> autoToggle;
    std::unique_ptr<juce::ButtonParameterAttachment> gateButton, syncButton;
    std::unique_ptr<staple::ThresholdAttachment> threshold;
    std::unique_ptr<juce::SliderParameterAttachment> releaseDial, duckDial, attackDial, rangeDial;
    juce::ParameterAttachment gateChanges;
    std::unique_ptr<juce::ParameterAttachment> automaticChanges, syncChanges, sectionChanges;
};

} // namespace plugkit::ui
