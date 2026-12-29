#pragma once

#include "TimeEffectActions.h"
#include "FooterSelector.h"
#include "PluginFooter.h"
#include "staple/controls/ControlStrip.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/SectionTab.h"
#include "staple/controls/SegmentedSwitch.h"
#include "staple/controls/Wheel.h"

#include <algorithm>
#include <array>

namespace plugkit::ui::delay
{
// The editor calls the host's By Style choice Auto. Keep its automation index.
inline staple::ChoiceChip::Config timeChangeLabels()
{
    const auto name = [] (int i) -> juce::String { return i == 0 ? "Auto" : i == 1 ? "Glide" : "Jump"; };
    return { .text = name, .item = name };
}

inline void mountRouting (PluginFooter& footer, FooterSelector& change, FooterSelector& stereo, FooterSelector& start)
{
    stereo.chip().setTitle ("Delay Mode");
    staple::setHelp (change, "Auto follows Style. Tape and Analog glide. Clean and Lo-Fi jump.", "Time Change");
    staple::setHelp (stereo, "Single: one delay. Dual: a Time per side. Ping-Pong: echoes bounce left and right.", "Delay Mode");
    staple::setHelp (start, "Choose which side plays the first Ping-Pong repeat.", "Start Side");
    // Start expands into the free space so a Ping-Pong pick never moves Mode.
    footer.addRight (start);
    footer.addRight (stereo);
    footer.addRight (change);
}

inline void showStartSide (FooterSelector& stereo, FooterSelector& start, bool pingPong)
{
    if (! pingPong && start.hasKeyboardFocus (true))
        stereo.chip().grabKeyboardFocus();
    start.setVisible (pingPong);
}

inline constexpr auto monoTimeHelp = "Set the interval between echoes. On mono tracks Time uses the left interval.";
inline constexpr auto monoGateHelp = "Open the wet gate to set threshold and timing. Duck works independently.";
inline constexpr auto monoTapHelp = "Tap the beat to set the mono delay interval.";

inline void configureMonoDuck (staple::LabelledKnob& duck)
{
    duck.setLook (staple::Knob::Look::refined, staple::Icon::duck);
    duck.setHint ("Lower the echoes while the key plays. Double-click for Off.");
    staple::setHelp (duck.knob(), duck.hintText(), "Duck");
    staple::useUnitEntry (duck.knob(), "%");
    duck.knob().setArrowSteps (1.0, 0.1);
}

inline constexpr auto timeHelp = "How far apart the echoes are. Turn the outer ring for Spread between left and right.";

inline constexpr const char* timeHint (bool dual, bool right, bool pingPong)
{
    if (dual)
        return right ? "Turn Time to change Right only. Tap tempo sets both channels."
                     : "Turn Time to change Left only. Tap tempo sets both channels.";
    if (pingPong)
        return "Set the repeat interval. Turn the outer ring for Cross to send repeats to the opposite side.";
    return timeHelp;
}

inline void configureTaps (staple::IconButton& tapsButton)
{
    tapsButton.setClickingTogglesState (true);
    tapsButton.setTitle ("Edit taps");
    tapsButton.setIconSize (15.0f);
    tapsButton.setLitColour (staple::tokens::colour::anSc);
    staple::setHelp (tapsButton, "Adds taps between the echoes, for a rhythm. On Trail, drag a tap for its time and level, "
                                 "double-click to add or remove one, right-click for patterns.", "Edit taps");
}

inline constexpr auto tapHelp = "Tap the beat to set both channels. In Dual, turn Time to change only the selected side.";

inline void configureWheel (staple::Wheel& wheel, juce::RangedAudioParameter& feedback,
                            juce::RangedAudioParameter& style, staple::IconButton& tap, staple::IconButton& sync)
{
    wheel.setLook (staple::Knob::Look::refined);
    wheel.setSatellite (feedback, "Feedback", [] (double value) { return valueText::percent (value); },
                        "At zero the first echo still plays. Above 100% or with strong Resonance, repeats can sustain.");
    staple::useUnitEntry (*wheel.satellite(), "%");
    wheel.setChoiceDots (style, "Style changes saturation, Wow and the Auto time transition. Low Cut and Tone stay where you set them.");
    tap.setTitle ("Tap tempo");
    staple::setHelp (tap, tapHelp, "Tap tempo");
    wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, &tap);
    wheel.setCornerIcon (staple::Wheel::Corner::lowerRight, &sync);
}

inline void attachTime (staple::Wheel& wheel, juce::RangedAudioParameter& target, bool synced)
{
    staple::Wheel::Reading reading;
    if (! synced) reading = [] (double ms) { return valueText::time (ms); };
    wheel.setParameter (target, std::move (reading), timeHelp);
    timeEffect::configureTime (wheel.knob(), target, synced, false);
}

// The two parameters never act together. Only the displayed ring receives
// pointer, keyboard and readout edits. Keep its space reserved in Dual.
inline void selectRing (staple::Wheel& wheel, staple::ParameterRing& spread, staple::ParameterRing& cross,
                        bool single, bool pingPong)
{
    auto& active = pingPong ? cross : spread;
    auto& inactive = pingPong ? spread : cross;
    spread.setEnabled (single);
    cross.setEnabled (pingPong);
    if (active.getParentComponent() == &wheel && active.isVisible()) return;
    inactive.setVisible (false);
    active.setStyle (staple::ParameterRing::Style::hairline);
    wheel.addRing (active);
}

inline void configureDrive (staple::LabelledKnob& drive, staple::ParameterRing& wow)
{
    drive.setLook (staple::Knob::Look::refined, staple::Icon::clip);
    drive.setHint ("Turn Drive for grit. Use the outer Wow ring for tape wobble.");
    staple::setHelp (drive.knob(), drive.hintText(), "Drive");
    wow.setStyle (staple::ParameterRing::Style::hairline);
    wow.textFromValueFunction = [] (double amount) { return valueText::percent (amount); };
    wow.spokenValue = wow.textFromValueFunction;
    staple::useUnitEntry (wow, "%");
    staple::setHelp (wow, "Bend the pitch of repeats with tape wobble. Double-click to reset.", "Wow");
}

inline juce::Rectangle<int> layOut (juce::Rectangle<int> area, staple::ControlStrip& strip, staple::Wheel& wheel,
                                    const std::array<staple::LabelledKnob*, 6>& dials,
                                    staple::ParameterRing& lowCut, staple::ParameterRing& wow, staple::ParameterRing& duck,
                                    staple::SegmentedSwitch& channels, juce::Component& pitchMirror,
                                    juce::Component& pitchLoop, staple::SectionTab& tab)
{
    namespace layout = staple::tokens::layout;
    const float diameter = wheel.knob().getDiameter();
    const auto bounds = timeEffect::stripBounds (area, *dials[3], diameter);
    strip.setBounds (bounds);
    const int line = staple::ControlStrip::displayBottom (bounds, diameter);
    const auto first = timeEffect::layOutStrip (strip, wheel, *dials[1], *dials[2], *dials[3], *dials[4], *dials[5], lowCut, duck, tab);
    dials[0]->alignInColumn (first, first.getY(), first.getBottom());
    wow.setBounds (dials[4]->knob().getBounds() + dials[4]->getPosition());
    const auto& pitch = dials[0]->knob();
    pitchMirror.setBounds (staple::Wheel::cornerBounds (pitch, *strip.getParentComponent(), staple::Wheel::Corner::upperLeft));
    pitchLoop.setBounds (staple::Wheel::cornerBounds (pitch, *strip.getParentComponent(), staple::Wheel::Corner::upperRight));
    channels.setBounds (dials[2]->getBounds().getCentreX() - channels.idealWidth() / 2, line + 4, channels.idealWidth(), 22);
    return area.withBottom (line).withTrimmedRight (layout::meterWidth + layout::gap);
}
} // namespace plugkit::ui::delay
