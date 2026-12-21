#pragma once

#include "TimeEffectActions.h"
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

inline void configureWheel (staple::Wheel& wheel, juce::RangedAudioParameter& feedback,
                            juce::RangedAudioParameter& style, staple::IconButton& tap, staple::IconButton& sync)
{
    wheel.setLook (staple::Knob::Look::refined);
    wheel.setSatellite (feedback, "Feedback", [] (double value) { return valueText::percent (value); },
                        "How many times the echoes repeat.");
    staple::useUnitEntry (*wheel.satellite(), "%");
    wheel.setChoiceDots (style, "Choose the echo character and set Low Cut and Tone together.");
    tap.setTitle ("Tap tempo");
    staple::setHelp (tap, "Tap the beat to set both channels. In Dual, turn Time to change only the selected side.", "Tap tempo");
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

// Match Reverb's strip, with extra clearance for the Time ring. The tab opens
// above Mix without changing the panel width or moving the timing controls.
inline juce::Rectangle<int> layOut (juce::Rectangle<int> area, staple::ControlStrip& strip, staple::Wheel& wheel,
                                    const std::array<staple::LabelledKnob*, 8>& dials,
                                    staple::ParameterRing& lowCut, staple::ParameterRing& width,
                                    staple::SegmentedSwitch& channels, juce::Component& pitchMirror,
                                    juce::Component& pitchLoop, staple::SectionTab& tab)
{
    namespace spacing = staple::tokens::strip;
    namespace layout = staple::tokens::layout;
    using staple::ControlStrip;
    using staple::LabelledKnob;
    constexpr int bottomGap = 12, tabGap = 4;
    const int tabHeight = staple::SectionTab::idealHeight();
    const float diameter = wheel.knob().getDiameter();
    int tallest = 0;
    for (auto* dial : dials) tallest = std::max (tallest, dial->idealHeight());
    const auto bounds = ControlStrip::bounds (area, tabHeight + tabGap + tallest + bottomGap, diameter);
    const int centre = bounds.getCentreX();
    const int line = ControlStrip::displayBottom (bounds, diameter);
    const int names = bounds.getBottom() - bottomGap - LabelledKnob::labelHeight;
    strip.setBounds (bounds);
    strip.setBulge (static_cast<float> (centre - bounds.getX()), diameter);
    wheel.setBounds (centre - wheel.idealWidth() / 2, names - wheel.labelTop(), wheel.idealWidth(), wheel.idealHeight());

    constexpr int inner = spacing::mediumToWheel, next = inner + spacing::toMedium;
    constexpr int third = next + spacing::smallPitch, outer = third + spacing::smallPitch;
    constexpr std::array offsets { -outer, -third, -next, -inner, inner, next, third, outer };
    const double fit = std::min (1.0, (bounds.getWidth() * 0.5 - layout::gap) / (outer + static_cast<double> (staple::tokens::knob::refined::small)));
    for (size_t i = 0; i < dials.size(); ++i)
    {
        auto& dial = *dials[i];
        const int x = centre + juce::roundToInt (offsets[i] * fit);
        const int w = std::max (dial.knob().getIdealSize(), juce::roundToInt (spacing::smallPitch * fit));
        dial.setBounds (x - w / 2, names - dial.labelTop(), w, dial.idealHeight());
    }
    lowCut.setBounds (dials[4]->knob().getBounds() + dials[4]->getPosition());
    width.setBounds (dials[7]->knob().getBounds() + dials[7]->getPosition());
    const auto& pitch = dials[0]->knob();
    pitchMirror.setBounds (staple::Wheel::cornerBounds (pitch, *strip.getParentComponent(), staple::Wheel::Corner::upperLeft));
    pitchLoop.setBounds (staple::Wheel::cornerBounds (pitch, *strip.getParentComponent(), staple::Wheel::Corner::upperRight));
    channels.setBounds (dials[3]->getBounds().getCentreX() - channels.idealWidth() / 2, line + tabGap, channels.idealWidth(), 22);
    const int tabX = std::min (dials[7]->getBounds().getCentreX() - tab.idealWidth() / 2, bounds.getRight() - layout::gap - tab.idealWidth());
    tab.setBounds (tabX, line + tabGap, tab.idealWidth(), tabHeight);
    return area.withBottom (line).withTrimmedRight (layout::meterWidth + layout::gap);
}
} // namespace plugkit::ui::delay
