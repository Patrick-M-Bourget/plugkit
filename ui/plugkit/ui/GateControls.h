#pragma once

#include "plugkit/ui/staple/controls/ParseValue.h"
#include "DetectorActions.h"
#include "ThresholdLine.h"
#include "TimeEffectView.h"
#include "staple/Fonts.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/MainPanelRow.h"
#include "staple/controls/SegmentedSwitch.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/EnvelopeInset.h"
#include "staple/controls/HeroControl.h"
#include "staple/controls/HeroRow.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/RangeRing.h"

namespace plugkit::ui::gate
{
inline juce::String characterText (double c)
{
    return c < 0.2 ? "Tight" : c < 0.4 ? "Fairly tight" : c < 0.6 ? "Balanced" : c < 0.8 ? "Fairly natural" : "Natural";
}

inline std::array<juce::NormalisableRange<double>, 3> timingTravel (double attackMin, double attackMax, double holdMax,
                                                                   double releaseMin, double releaseMax)
{
    juce::NormalisableRange<double> hold { 0, holdMax };
    hold.setSkewForCentre (50.0);
    const auto logTime = [] (double low, double high) {
        return juce::NormalisableRange<double> { low, high,
            [] (double start, double end, double share) { return start * std::pow (end / start, share); },
            [] (double start, double end, double value) { return std::log (value / start) / std::log (end / start); } };
    };
    return { logTime (attackMin, attackMax), hold, logTime (releaseMin, releaseMax) };
}

// A tenth of a millisecond would round Gate1's fastest attacks down to zero.
inline juce::String timeText (double ms)
{
    return valueText::time (ms, ms < 0.95 ? valueText::TimeDecimals { .belowTenMs = 2 } : valueText::TimeDecimals {});
}

inline constexpr std::array<const char*, 3> timingNames { "Attack", "Hold", "Release" };

// Travel and readouts always use milliseconds. For automated trims the editor supplies
// timeNow and valueFor on each part to translate between the trim and the effective time.
inline std::vector<staple::EnvelopeInset::Part> timingParts (juce::RangedAudioParameter& attack, juce::RangedAudioParameter& hold,
                                                              juce::RangedAudioParameter& release,
                                                              const std::array<juce::NormalisableRange<double>, 3>& travel)
{
    using Part = staple::EnvelopeInset::Part;
    constexpr std::array kinds { Part::Kind::rise, Part::Kind::hold, Part::Kind::fall };
    const std::array parameters { &attack, &hold, &release };
    std::vector<Part> parts;
    for (size_t i = 0; i < timingNames.size(); ++i)
    {
        const auto& range = travel[i];
        parts.push_back ({ .name = timingNames[i],
                           .parameter = parameters[i],
                           .kind = kinds[i],
                           .positionOf = [range] (double ms) {
                               return static_cast<float> (range.convertTo0to1 (range.snapToLegalValue (ms)));
                           },
                           .timeAt = [range] (float position) {
                               return range.convertFrom0to1 (juce::jlimit (0.0, 1.0, static_cast<double> (position)));
                           },
                           .text = timeText });
    }
    return parts;
}

// One layout for the product and Gallery. All dimensions are logical pixels.
inline constexpr int windowWidth = 960, windowHeight = 680;
inline constexpr float sideDiameter = 46.0f;
inline constexpr int buttonSize = 24;

struct PanelControls
{
    staple::ControlSlab& slab;
    staple::HeroRow& heroes;
    staple::SegmentedSwitch& mode;
    staple::LabelledKnob &attack, &hold, &release, &lookahead, &ratio, &lowCut, &highCut;
    staple::ParameterRing& knee;
    staple::IconButton &aheadOn, &lowOn, &highOn, &listen;
    staple::SegmentedSwitch& slope;
    juce::Label &timing, &detector, &unit;
};

inline void configurePanel (PanelControls c)
{
    staple::setHelp (c.lowOn, "Turns the low cut on what the gate listens to on or off.", "Low cut");
    staple::setHelp (c.highOn, "Turns the high cut on what the gate listens to on or off.", "High cut");
    staple::setHelp (c.listen, "Hear what the gate is listening to.", "Key Listen");
    staple::setHelp (c.aheadOn, "Turns Lookahead on or off. On adds latency.", "Lookahead");
    staple::setHelp (c.mode, "Gate cuts the gaps. Duck turns the sound down while the key plays.", "Gate Mode");
    staple::setHelp (c.slope, "How steep the key filters cut.", "Slope");
    for (auto* dial : { &c.attack, &c.hold, &c.release, &c.lookahead, &c.ratio, &c.lowCut, &c.highCut })
        dial->setLook (staple::Knob::Look::refined);
    c.knee.setStyle (staple::ParameterRing::Style::hairline);
    // Time trims read the resulting time, including the selected source and Character.
    for (auto* dial : { &c.attack, &c.hold, &c.release })
        dial->knob().setNumericFace ([dial] (double) { return dial->valueText(); });
    c.lookahead.knob().setNumericFace (timeText);
    staple::useUnitEntry (c.lookahead.knob(), "ms");
    staple::useUnitEntry (c.lowCut.knob(), "Hz");
    staple::useUnitEntry (c.highCut.knob(), "Hz");
    c.ratio.knob().setNumericFace ([dial = &c.ratio] (double) { return dial->valueText(); });
    for (auto* dial : { &c.lowCut, &c.highCut })
        dial->knob().setNumericFace ([] (double hz) { return valueText::frequency (hz); });
    const auto caption = [] (juce::Label& label, const juce::String& text, bool unit = false) {
        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centredLeft);
        label.setBorderSize ({});
        label.setColour (juce::Label::textColourId, staple::tokens::colour::refinedLabel);
        label.setFont (unit ? staple::font (10.0f, staple::Weight::medium) : staple::captionFont());
        label.setInterceptsMouseClicks (false, false);
        label.setAccessible (false);
    };
    caption (c.timing, "TIMING");
    caption (c.detector, "DETECTOR");
    caption (c.unit, "dB/oct", true);
    c.mode.setRefined (true);
    c.slope.setRefined (true);
    c.ratio.addAndMakeVisible (c.knee);
    // The hero row orders its own knobs. Follow the three groups from left to right.
    int order = 0;
    for (auto* item : std::initializer_list<juce::Component*> {
             &c.attack.knob(), &c.hold.knob(), &c.release.knob(), &c.aheadOn, &c.lookahead.knob(),
             &c.mode, &c.heroes, &c.listen, &c.slope, &c.ratio.knob(), &c.knee, &c.lowOn, &c.lowCut.knob(),
             &c.highOn, &c.highCut.knob() })
        item->setExplicitFocusOrder (++order);
}

inline void layOutPanel (PanelControls c, juce::Rectangle<int> area)
{
    namespace panel = staple::mainPanel;
    using Slab = staple::ControlSlab;
    // Equal wings keep Threshold centred, including at the minimum window size.
    constexpr int wing = 268, heading = buttonSize + 4;
    const int heroes = c.heroes.idealWidth();
    const auto bounds = Slab::floatingBounds (area, panel::rowWidth (wing, heroes, wing), heading + c.heroes.idealHeight());
    c.slab.setBounds (bounds);
    const auto content = Slab::contentArea (bounds);
    const int faceY = content.getY() + heading + c.heroes.faceCentreY();
    auto row = panel::layOut (content, wing, heroes, wing, faceY, buttonSize);
    for (auto& d : row.dividers) d -= bounds.getPosition();
    c.slab.setDividers (std::move (row.dividers));
    c.heroes.setBounds (row.heroes.withTrimmedTop (heading));

    const int y = content.getY();
    c.mode.setBounds (juce::Rectangle<int> (c.mode.idealWidth(), c.mode.height).withCentre ({ content.getCentreX(), y + buttonSize / 2 }));
    c.timing.setBounds (row.left.getX(), y, wing, buttonSize);
    auto top = juce::Rectangle<int> (row.right.getX(), y, wing, buttonSize);
    c.unit.setBounds (top.removeFromRight (37));
    top.removeFromRight (4);
    const int slopeWidth = std::min (108, c.slope.idealWidth());
    c.slope.setBounds (top.removeFromRight (slopeWidth).withSizeKeepingCentre (slopeWidth, c.slope.height));
    top.removeFromLeft (8);
    c.detector.setBounds (top.removeFromLeft (72));
    c.listen.setBounds (top.removeFromLeft (buttonSize));

    const int labelY = content.getBottom() - staple::HeroControl::titleHeight;
    const auto dial = [=] (staple::LabelledKnob& k, juce::Rectangle<int> column) {
        k.alignInColumn (column, faceY, labelY);
    };
    const auto switched = [&] (staple::IconButton& power, staple::LabelledKnob& k, juce::Rectangle<int> column) {
        power.setBounds (column.removeFromLeft (buttonSize).withSizeKeepingCentre (buttonSize, buttonSize));
        dial (k, column);
    };
    auto left = row.left;
    dial (c.attack, left.removeFromLeft (56));
    dial (c.hold, left.removeFromLeft (56));
    dial (c.release, left.removeFromLeft (56));
    c.aheadOn.setBounds (left.removeFromLeft (20));
    dial (c.lookahead, left);
    auto right = row.right;
    dial (c.ratio, right.removeFromLeft (76));
    c.knee.setBounds (c.ratio.knob().getBounds());
    switched (c.lowOn, c.lowCut, right.removeFromLeft (96));
    switched (c.highOn, c.highCut, right);
}

// Both owners supply the same existing controls and attach their own parameters.
inline void configureRow (staple::HeroRow& row, staple::HeroControl& character, staple::HeroControl& threshold,
                          staple::HeroControl& depth, staple::RangeRing& ring, juce::RangedAudioParameter& hysteresis)
{
    for (auto* hero : { &character, &threshold, &depth })
    {
        hero->knob().setLook (staple::Knob::Look::refined);
        row.add (*hero);
    }
    character.knob().textFromValueFunction = characterText;
    character.knob().spokenValue = characterText;
    depth.knob().spokenValue = [] (double value) { return valueText::signedDb (-value); };
    character.knob().setGlyph (staple::Icon::character);
    character.setEnds ("Tight", "Natural");
    character.setHint ("Move Attack, Hold and Release together for the selected source.");
    depth.knob().setGlyph (staple::Icon::distance);
    depth.setHint ("Set the maximum attenuation in Gate or Duck mode.");
    threshold.knob().setDecibelFace();
    staple::useUnitEntry (threshold.knob(), "dB");
    staple::useUnitEntry (ring, "dB");
    // Depth is stored as a positive attenuation and displayed as a cut.
    staple::useUnitEntry (depth.knob(), "dB");
    depth.knob().parseTypedValue = [parse = depth.knob().parseTypedValue] (const juce::String& text) -> std::optional<double> {
        if (auto value = parse (text)) return std::abs (*value);
        return {};
    };
    threshold.setHint ("Set the opening level. Drag the outer ring to adjust hysteresis.");
    ring.describe (hysteresis);
    ring.textFromValueFunction = [] (double db) { return valueText::signedDb (db, { .plus = false }); };
    ring.spokenValue = ring.textFromValueFunction;
    ring.setDoubleClickReturnValue (true, hysteresis.convertFrom0to1 (hysteresis.getDefaultValue()));
    ring.setPlacement (staple::RangeRing::Placement::belowValue);
    ring.setLane (staple::ParameterRing::lane, staple::ParameterRing::offset);
    ring.setActive (true);
    threshold.addRing (ring);
    staple::setHelp (ring, "Set how far below Threshold the signal must fall to close the gate.", "Hysteresis");
}

inline constexpr float depthFloorFromBottom = 44.0f;

struct MeterBounds
{
    juce::Rectangle<int> reduction, output;
};

// The graph fades behind the bell. Stop both meters at the slab and keep
// all three guide hit areas on exactly the same scale as the traces.
inline MeterBounds layOutGraph (juce::Rectangle<int> area, const staple::ControlSlab& slab, juce::Component& graph,
                               ThresholdLine& open, CloseLine& close, DepthLine& floor, staple::EnvelopeInset& timing)
{
    namespace layout = staple::tokens::layout;
    constexpr int width = layout::meterWidth, gap = layout::gap;
    auto plot = area.withBottom (staple::ControlSlab::displayBottom (slab.getBounds()));
    auto meters = plot.removeFromRight (2 * width + gap).withBottom (slab.getY());
    plot.removeFromRight (gap);
    graph.setBounds (plot);
    open.setBounds (plot);
    close.setBounds (plot);
    floor.setBounds (plot);
    timing.setBounds (plot.getX() + TimeEffectView::switchLeft, plot.getY() + TimeEffectView::switchTop,
                      timing.idealWidth(), staple::EnvelopeInset::height);
    open.keepPillClearOf (open.getLocalArea (&timing, timing.getLocalBounds()).toFloat());
    floor.keepFloorAbove (depthFloorFromBottom);
    return { meters.removeFromLeft (width), meters.withTrimmedLeft (gap) };
}

inline void linkGuides (staple::Knob& threshold, staple::Knob& depth, ThresholdLine& open, CloseLine& close, DepthLine& floor)
{
    // Tab and assistive technology already reach these values on their knobs.
    for (auto* guide : std::initializer_list<KeyboardSlider*> { &open, &close, &floor })
    {
        guide->setAccessible (false);
        guide->setWantsKeyboardFocus (false);
    }
    staple::setHelp (open, "Drag up or down. Sound under this line is turned down; higher gates more.", "Gate Threshold");
    staple::setHelp (floor, "Drag down for deeper gaps between hits; full depth is silence.", "Depth");
    staple::setHelp (close, "Drag down so the gate closes further under the threshold and doesn't chatter.", "Hysteresis");

    using SafeKnob = juce::Component::SafePointer<staple::Knob>;
    open.onGuideHover = [knob = SafeKnob (&threshold)] (bool on) { if (knob) knob->highlightFromGraph (on, false); };
    close.onGuideHover = [knob = SafeKnob (&threshold)] (bool on) { if (knob) knob->highlightFromGraph (on, true); };
    floor.onGuideHover = [knob = SafeKnob (&depth)] (bool on) { if (knob) knob->highlightFromGraph (on, false); };
    const auto light = [] (auto guide, bool on) {
        if (guide && guide->controlHighlighted != on)
        {
            guide->controlHighlighted = on;
            guide->repaint();
        }
    };
    threshold.onLitChange = [&threshold, light, line = juce::Component::SafePointer<ThresholdLine> (&open),
                             offset = juce::Component::SafePointer<CloseLine> (&close)] {
        light (line, threshold.isLit());
        light (offset, threshold.isRingLit());
    };
    depth.onLitChange = [&depth, light, line = juce::Component::SafePointer<DepthLine> (&floor)] { light (line, depth.isLit()); };
}
} // namespace plugkit::ui::gate
