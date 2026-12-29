#pragma once

#include "EditHistory.h"
#include "staple/Fonts.h"
#include "staple/controls/LabelledKnob.h"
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

// Parameter wiring for the existing Duck & Gate slide-out. The caller owns the panel, power and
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

    static void helpTab (staple::SectionTab& tab, const char* hint = "Open the wet gate to set threshold and timing. Duck is on the Width ring.")
    {
        tab.face().setTitle ("Gate controls");
        for (auto* button : { &tab.face(), static_cast<juce::Button*> (tab.openButton()) })
            staple::setHelp (*button, hint, "Gate");
    }

    static void attachTab (staple::SectionTab& tab, staple::SlideOutPanel& panel, TimeEffectView& display,
                           std::function<void (bool)> onOpen = {})
    {
        tab.setOpener (std::move (onOpen));
        helpTab (tab);
        tab.setCard (panel, tab, [&display] { return display.duckGateArea(); });
    }

    struct Parameters
    {
        juce::RangedAudioParameter &gate, &threshold, &release, &automatic, &hold, &holdNote, &sync;
    };

    WetGateBinding (staple::SlideOutPanel& panel, staple::IconButton& power, Parameters params, EditHistory& history)
        : card (panel), controls (params), gatePower (power), edits (history), release (panel.firstKnob()),
          time (release, params.hold), notes (release, params.holdNote),
          gateChanges (params.gate, [this] (float) { refresh(); }),
          automaticChanges (params.automatic, [this] (float) { refresh(); }),
          thresholdChanges (params.threshold, [this] (float) { refresh(); })
    {
        namespace colour = staple::tokens::colour;
        card.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
        power.setTitle ("Gate");
        power.setClickingTogglesState (true);
        power.setLitColour (colour::curveMain);
        staple::setHelp (power, "Enable Gate to adjust threshold and timing. Duck works independently.", "Gate");
        gateButton = std::make_unique<juce::ButtonParameterAttachment> (params.gate, power);
        card.setAccentColour (colour::dynRange);

        autoButton.setTitle ("Auto Gate");
        autoButton.setClickingTogglesState (true);
        autoButton.setLitColour (colour::curveMain);
        staple::setHelp (autoButton, "Follow the key automatically. Set duration with Hold. Turn off for manual Threshold and Release.", "Auto Gate");
        autoToggle = std::make_unique<juce::ButtonParameterAttachment> (params.automatic, autoButton);
        card.setIcons (&autoButton, &power);

        auto& fader = card.threshold();
        fader.setName (params.threshold.getName (64));
        fader.setTitle (fader.getName());
        staple::setHelp (fader, "The bar shows the key. Set the closing threshold manually or use A for automatic timing.", "Gate Threshold");
        threshold = std::make_unique<staple::ThresholdAttachment> (fader, params.threshold, nullptr, &history);

        gateStatus.setAccessible (false);
        gateStatus.setInterceptsMouseClicks (false, false);
        gateStatus.setFont (staple::readoutValueFont());
        gateStatus.setJustificationType (juce::Justification::centred);
        gateStatus.setBorderSize ({});
        card.setMiddle (&gateStatus);

        release.setBipolar (false);
        release.setLook (staple::Knob::Look::refined);
        release.setGlyph (staple::Icon::release);
        release.setName (params.release.getName (64));
        release.setTitle (release.getName());
        staple::setHelp (release, "How fast the gate closes once the key stops.", release.getName());
        releaseDial = std::make_unique<juce::SliderParameterAttachment> (params.release, release);
        release.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
        staple::useUnitEntry (release, "ms");
        bindHold();
        refresh();
    }

    staple::ParameterRing& holdRing() { return time; }
    staple::ParameterRing& noteRing() { return notes; }
    staple::IconButton& holdSyncButton() { return sync; }

    // Older Reverb sessions can automate a combined bypass. Offer a way back
    // without introducing a second power switch or changing the saved Gate state.
    void bindSectionBypass (juce::RangedAudioParameter& bypass, staple::ParameterRing& duck)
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
        card.setMiddle (nullptr);
        card.setIcons (nullptr, &gatePower);
        card.setKnobIcon (nullptr);
    }

    enum class KeyFeed { host, simulated };

    static void helpKey (staple::ChoiceChip& key, KeyFeed feed = KeyFeed::host)
    {
        staple::setHelp (key, feed == KeyFeed::host ? "Trigger Duck and Gate from this track or a sidechain. No bus? Enable the sidechain in your DAW."
                                                    : "Trigger Duck and Gate from this input or a simulated external sidechain.", "Key");
    }

private:
    void bindHold()
    {
        auto& noteParameter = controls.holdNote;
        for (auto* ring : { &time, &notes })
        {
            ring->setStyle (staple::ParameterRing::Style::hairline);
            ring->setColour (staple::tokens::colour::dynRange);
        }
        time.textFromValueFunction = [] (double ms) { return valueText::time (ms); };
        time.spokenValue = time.textFromValueFunction;
        staple::useUnitEntry (time, "ms");
        notes.textFromValueFunction = [&noteParameter] (double index) {
            return noteParameter.getText (noteParameter.convertTo0to1 (static_cast<float> (index)), 64);
        };
        notes.spokenValue = notes.textFromValueFunction;
        staple::useNoteEntry (notes, noteParameter.getNumSteps());
        staple::setHelp (time, "Set how long the gate stays open before release begins.", "Gate Hold");
        staple::setHelp (notes, "Set Hold in beats, up to one second.", "Gate Hold");
        syncButton = timeEffect::bindSync (sync, controls.sync, timeEffect::Target::gateHold);
        card.setKnobIcon (&sync);
        syncChanges = std::make_unique<juce::ParameterAttachment> (controls.sync, [this] (float value) {
            auto& active = value > 0.5f ? notes : time;
            if (active.getParentComponent() != &card)
            {
                (value > 0.5f ? time : notes).setVisible (false);
                // setStyle also routes the knob’s pointer and readout to this ring.
                active.setStyle (staple::ParameterRing::Style::hairline);
                card.addRing (active);
            }
        });
        syncChanges->sendInitialUpdate();
    }

    void refresh()
    {
        const bool enabled = ! suspended && controls.gate.getValue() >= 0.5f;
        const bool automatic = controls.automatic.getValue() >= 0.5f;
        const auto db = controls.threshold.convertFrom0to1 (controls.threshold.getValue());
        gateStatus.setText (suspended ? "Restore" : ! enabled ? "Gate off" : automatic ? "Auto" : valueText::signedDb (db),
                            juce::dontSendNotification);
        gateStatus.setColour (juce::Label::textColourId, enabled ? staple::tokens::colour::text1 : staple::tokens::colour::text2);
        if (sectionChanges) gatePower.setToggleState (enabled, juce::dontSendNotification);
        autoButton.setEnabled (enabled);
        card.threshold().setEnabled (enabled && ! automatic);
        release.setEnabled (enabled && ! automatic);
        time.setEnabled (enabled);
        notes.setEnabled (enabled);
        sync.setEnabled (enabled);
    }

    staple::SlideOutPanel& card;
    Parameters controls;
    staple::IconButton& gatePower;
    EditHistory& edits;
    bool suspended = false;
    staple::Knob& release;
    staple::ParameterRing time, notes;
    staple::IconButton sync { "Gate Hold Sync", staple::Icon::note };
    staple::IconButton autoButton { "Auto Gate", staple::Icon::automatic };
    juce::Label gateStatus;
    std::unique_ptr<juce::ButtonParameterAttachment> autoToggle, gateButton, syncButton;
    std::unique_ptr<staple::ThresholdAttachment> threshold;
    std::unique_ptr<juce::SliderParameterAttachment> releaseDial;
    juce::ParameterAttachment gateChanges, automaticChanges, thresholdChanges;
    std::unique_ptr<juce::ParameterAttachment> syncChanges, sectionChanges;
};

} // namespace plugkit::ui
