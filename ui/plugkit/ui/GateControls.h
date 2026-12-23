#pragma once

#include "plugkit/ui/staple/controls/ParseValue.h"
#include "AssumedSampleRate.h"
#include "DetectorActions.h"
#include "eq/BandEditing.h"
#include "eq/EqDisplay.h"
#include "eq/EqHost.h"
#include "staple/controls/SectionTab.h"
#include "FooterPopoverFrame.h"
#include "PopoverSlider.h"
#include "FooterReadout.h"
#include "FooterSelector.h"
#include "PluginFooter.h"
#include "ThresholdLine.h"
#include "TimeEffectView.h"
#include "staple/Fonts.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/ControlStrip.h"
#include "staple/controls/SegmentedSwitch.h"
#include "ValueText.h"
#include "staple/Help.h"
#include "staple/controls/EnvelopeInset.h"
#include "staple/controls/HeroControl.h"
#include "staple/controls/Wheel.h"
#include "staple/controls/MainPanelRow.h"
#include "staple/controls/LabelledKnob.h"
#include "staple/controls/ParameterRing.h"
#include "staple/controls/RangeRing.h"

namespace plugkit::ui::gate
{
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
inline constexpr int windowWidth = staple::tokens::layout::editorSmallWidth, windowHeight = staple::tokens::layout::editorSmallHeight;
inline constexpr float sideDiameter = 66.0f;
inline constexpr int buttonSize = 24;
inline constexpr float wheelDiameter = staple::tokens::knob::refined::wheelCompact, heroDiameter = 76.0f;
inline juce::String thresholdText (double db) { return valueText::signedDb (db); }
inline juce::String depthText (double db) { return valueText::signedDb (-db, { .plus = false }); }

struct MainControls
{
    staple::HeroControl& ratio;
    staple::Wheel& threshold;
    staple::HeroControl& depth;
};

// The model binds the same controls in both the product and the Gallery.
struct Response
{
    staple::HeroControl hero { "Ratio", "Set expansion below Threshold. The outer ring adjusts Knee.", heroDiameter };
    staple::ParameterRing knee;
    juce::SliderParameterAttachment ratio;
    juce::ParameterAttachment mode;

    Response (juce::RangedAudioParameter& strength, juce::RangedAudioParameter& softness,
              juce::RangedAudioParameter& gateMode, std::function<juce::String (double)> reading)
        : knee (hero.knob(), softness), ratio (strength, hero.knob()),
          mode (gateMode, [this] (float index) { hero.setEnabled (index < 0.5f); })
    {
        auto& dial = hero.knob();
        dial.setLook (staple::Knob::Look::refined);
        dial.setNumericFace (reading);
        staple::useUnitEntry (dial, ":1");
        dial.setName ("Gate Ratio");
        dial.setTitle ("Gate Ratio");
        dial.textFromValueFunction = reading;
        knee.setStyle (staple::ParameterRing::Style::hairline);
        knee.textFromValueFunction = [] (double db) { return valueText::signedDb (db, { .plus = false }); };
        knee.spokenValue = knee.textFromValueFunction;
        hero.addRing (knee);
        staple::setHelp (knee, "Soften the transition around the threshold.", "Knee");
        staple::setHelp (dial, "Set the amount of expansion below Threshold. The outer ring adjusts Knee.", "Gate Ratio");
        mode.sendInitialUpdate();
    }
};

// One explicit enable switch. A zero advance still costs the fixed host delay.
struct Lookahead final : FooterPopoverFrame
{
    FooterReadout readout { "Gate Lookahead", "Lookahead", "" };
    staple::IconButton power { "Gate Lookahead On", staple::Icon::power };
    PopoverSlider time { PopoverSlider::Fill::fromLeft, "Gate Lookahead Time" };

    Lookahead (juce::RangedAudioParameter& on, juce::RangedAudioParameter& ms)
    {
        setTitle ("Lookahead");
        detector::configureSwitch (power, true);
        power.setIconSize (13);
        time.setArrowSteps (0.5, 0.1);
        time.readout = [] (double value) { return PopoverSlider::Readout { "Advance", {}, timeText (value) }; };
        addAndMakeVisible (power);
        addAndMakeVisible (time);
        enabled = std::make_unique<juce::ButtonParameterAttachment> (on, power);
        duration = std::make_unique<juce::SliderParameterAttachment> (ms, time);
        staple::setHelp (readout, "Set how far ahead to listen. Enabling Lookahead adds 10 ms of host latency.", "Lookahead");
        staple::setHelp (power, "Enable Lookahead to anticipate transients. Adds 10 ms of host latency even at 0 ms.", "Lookahead");
        staple::setHelp (time, "Drag to open before a transient. Host latency stays at 10 ms even at 0 ms.", "Lookahead");
        power.onStateChange = [this] { followProcessor(); };
        time.onValueChange = [this] { followProcessor(); };
        const int headerWidth = row + 6 + staple::textWidth (headerFont(), "Lookahead") + staple::tokens::footer::gap
                              + staple::textWidth (headerFont(), "Latency 10 ms");
        setCardSize (2 * inset + headerWidth, 2 * inset + row + 8 + PopoverSlider::height);
        followProcessor();
    }

    void resized() override
    {
        auto area = getCardBounds().reduced (inset);
        power.setBounds (area.removeFromTop (row).removeFromLeft (row));
        time.setBounds (area.removeFromBottom (PopoverSlider::height));
    }

    void paint (juce::Graphics& g) override
    {
        FooterPopoverFrame::paint (g);
        auto line = getCardBounds().reduced (inset).removeFromTop (row).withTrimmedLeft (row + 6);
        g.setFont (headerFont());
        g.setColour (staple::tokens::colour::text2);
        g.drawText ("Lookahead", line, juce::Justification::centredLeft);
        g.drawText (getDescription(), line, juce::Justification::centredRight);
    }

private:
    static juce::Font headerFont() { return staple::font (staple::tokens::size::fs3); }
    static constexpr int inset = 12 + staple::tokens::popover::edge, row = 22;
    std::unique_ptr<juce::SliderParameterAttachment> duration;
    std::unique_ptr<juce::ButtonParameterAttachment> enabled;

    void followProcessor() override
    {
        const bool active = power.getToggleState();
        const auto label = "Lookahead " + (active ? timeText (time.getValue()) : juce::String ("Off"));
        if (label == readout.getButtonText()) return;
        readout.setButtonText (label);
        time.setEnabled (active);
        setDescription (active ? "Latency 10 ms" : "Latency 0 ms");
        repaint();
    }
};

inline void mountSettings (PluginFooter& footer, Lookahead& ahead, FooterSelector& mode)
{
    mode.chip().setTitle ("Gate Mode");
    staple::setHelp (mode, "Gate cuts the gaps. Duck turns the sound down while the key plays.", "Gate Mode");
    ahead.attachTo (ahead.readout, footer);
    footer.addRight (ahead.readout, [&ahead] {
        return ahead.readout.widestIdealWidth ({ "Lookahead Off", "Lookahead 0.88 ms", "Lookahead 10 ms" });
    });
    footer.addRight (mode);
}

// The same fixed-band EQ surface as Delay and Reverb. The detector has two
// independent enables and one shared slope choice, with no gain or Q parameters.
struct DetectorControls final : eq::EqHost
{
    using Param = juce::RangedAudioParameter;
    juce::AudioProcessorValueTreeState& state;
    EditHistory& edits;
    const std::atomic<float>& bypass;
    std::function<int (float*, int)> read;
    std::function<void()> skip;
    int capacity;
    eq::BandParameters bands;
    eq::BandEditing editing;
    staple::SegmentedSwitch views, slope;
    staple::IconButton listen { "Key Listen", staple::Icon::headphones };
    juce::Label unit;
    std::function<void (bool)> change, onListen;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 3> updates;
    eq::EqDisplay display;

    DetectorControls (juce::AudioProcessorValueTreeState& source, EditHistory& history, const std::atomic<float>& global,
                      Param& lowOn, Param& lowHz, Param& highOn, Param& highHz, Param& steepness,
                      int samples = 0, std::function<int (float*, int)> reader = {}, std::function<void()> discard = {})
        : state (source), edits (history), bypass (global), read (std::move (reader)), skip (std::move (discard)), capacity (samples),
          bands (source, 2, [&lowHz, &highHz] (int slot, const juce::String& field) -> juce::String {
              if (field == eq::field::frequency) return (slot == 1 ? lowHz : highHz).getParameterID();
              return {};
          }), editing (bands, history),
          views ("Display", { "Level", "Detector" }, [this] (int index) {
              views.setChosen (index);
              if (change) change (index == 1);
          }), slope (steepness), display (*this, editing)
    {
        views.setRefined (true);
        views.setChosen (0);
        slope.setRefined (true);
        detector::configureAudition (listen, [this] (bool held) { if (onListen) onListen (held); });
        display.cardDuringDrag = true;
        display.setHasFocusOutline (true);
        bands.setFixedName (1, "Low Cut");
        bands.setFixedName (2, "High Cut");
        const auto refresh = [this, &lowOn, &highOn, &steepness] (float) {
            const bool active = lowOn.getValue() >= 0.5f || highOn.getValue() >= 0.5f;
            slope.setEnabled (active);
            unit.setAlpha (active ? 1.0f : staple::tokens::motion::disabledAlpha);
            const double db = 12.0 * std::exp2 (steepness.convertFrom0to1 (steepness.getValue()));
            for (int slot : { 1, 2 })
            {
                BandSettings cut;
                cut.shape = slot == 1 ? Shape::LowCut : Shape::HighCut;
                cut.bypass = (slot == 1 ? lowOn : highOn).getValue() < 0.5f;
                cut.slope = db;
                cut.q = butterworthQ;
                bands.setFixed (slot, cut);
            }
        };
        const std::array inputs { &lowOn, &highOn, &steepness };
        for (size_t i = 0; i < inputs.size(); ++i)
            updates[i] = std::make_unique<juce::ParameterAttachment> (*inputs[i], refresh);
        refresh (0);
        bands.setDetector (1, lowOn);
        bands.setDetector (2, highOn);
        display.setDisplayHelp ("Drag a cut to activate and adjust it. Hover for controls or focus a node and press Return.", "Detector");
        unit.setFont (staple::font (staple::tokens::size::fs2, staple::Weight::medium));
        unit.setBorderSize ({});
        unit.setColour (juce::Label::textColourId, staple::tokens::colour::text2);
        unit.setAccessible (false);
        unit.setInterceptsMouseClicks (false, false);
        unit.setText ("dB/oct", juce::dontSendNotification);
        staple::setHelp (slope, "Enable a cut to set the slope shared by both filters.", "Slope");
        staple::setHelp (views, "View level history or edit detector filters.", "Display");
    }
    ~DetectorControls() override
    {
        releaseListen();
        listen.onStateChange = nullptr;
    }
    void releaseListen()
    {
        detector::releaseAudition (listen);
    }
    EditHistory& editHistory() override { return edits; }
    double sampleRate() const override { return sampleRateOrAssumed (state.processor); }
    const std::atomic<float>* globalBypass() const override { return &bypass; }
    AnalyzerSettings analyzerSettings() const override
    {
        AnalyzerSettings settings;
        settings.showPreEq = false;
        settings.showPostEq = bool (read);
        settings.peakHold = false;
        settings.showSidechain = false;
        return settings;
    }
    int analysisCapacity() const override { return capacity; }
    int readAnalysis (eq::Tap tap, float* out, int n) override { return tap == eq::Tap::postEq && read ? read (out, n) : 0; }
    void skipAnalysis (eq::Tap tap) override { if (tap == eq::Tap::postEq && skip) skip(); }

    void mount (juce::Component& parent)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &display, &views, &listen, &slope, &unit })
            parent.addAndMakeVisible (*c);
    }
    void layout (juce::Rectangle<int> plot, staple::EnvelopeInset& inset)
    {
        auto top = plot.reduced (12, 0).removeFromTop (36).withTrimmedTop (8);
        views.setBounds (top.removeFromLeft (views.idealWidth()).withSizeKeepingCentre (views.idealWidth(), views.height));
        top.removeFromLeft (8);
        listen.setBounds (top.removeFromLeft (24));
        top.removeFromRight (12);
        unit.setBounds (top.removeFromRight (40));
        top.removeFromRight (6);
        slope.setBounds (top.removeFromRight (slope.idealWidth()).withSizeKeepingCentre (slope.idealWidth(), slope.height));
        display.setBounds (plot.withTrimmedTop (40));
        inset.setTopLeftPosition (plot.getX() + 12, plot.getY() + 38);
    }
    void show (bool filters, std::initializer_list<juce::Component*> levels)
    {
        if (display.isVisible() != filters) releaseListen();
        for (auto* c : levels) c->setVisible (! filters);
        for (auto* c : std::initializer_list<juce::Component*> { &display, &slope, &unit })
            c->setVisible (filters);
    }
};

struct PanelControls
{
    staple::ControlStrip& slab;
    MainControls heroes;
    staple::LabelledKnob &attack, &release;
    staple::ParameterRing& hold;
};

inline void configureTiming (staple::LabelledKnob& attack, staple::LabelledKnob& release, staple::ParameterRing& hold)
{
    for (auto* dial : { &attack, &release })
    {
        dial->setLook (staple::Knob::Look::refined);
        staple::useUnitEntry (dial->knob(), "ms");
        dial->knob().setNumericFace ([dial] (double) { return dial->valueText(); });
    }
    attack.setHint ("Set how quickly the gate opens or ducking begins.");
    release.setHint ("Set the recovery time. Drag the ring for Hold.");
    hold.textFromValueFunction = timeText;
    hold.spokenValue = timeText;
    staple::useUnitEntry (hold, "ms");
    hold.setStyle (staple::ParameterRing::Style::hairline);
    release.addAndMakeVisible (hold);
    staple::setHelp (hold, "Keep the gate open before Release begins.", "Hold");
}

inline void configurePanel (PanelControls c)
{
    configureTiming (c.attack, c.release, c.hold);
    int order = 1;
    for (auto* cpt : std::initializer_list<juce::Component*> { &c.attack, &c.heroes.ratio, &c.heroes.threshold,
                                                               &c.heroes.depth, &c.release })
        cpt->setExplicitFocusOrder (order++);
}

inline constexpr int nameInset = 6 + staple::Wheel::labelHeight;

// A fixed centre and shared label baseline for the editor and the isolated study.
inline void layOutRow (MainControls controls, juce::Rectangle<int> area)
{
    auto [ratio, wheel, depth] = controls;
    const int x = area.getCentreX(), names = area.getBottom() - nameInset;
    // The wheel has no satellite or corner actions. Its face and ring own the centre column.
    constexpr int wheelWidth = 174;
    wheel.setBounds (x - wheelWidth / 2, names - wheel.labelTop(), wheelWidth, wheel.idealHeight());
    const auto hero = [names] (staple::HeroControl& dial, int centre) {
        constexpr int width = 106;
        dial.setBounds (centre - width / 2, names - dial.titleTop(), width, dial.idealHeight());
    };
    hero (ratio, x - 140);
    hero (depth, x + 140);
}

inline void layOutPanel (PanelControls c, juce::Rectangle<int> area)
{
    using Strip = staple::ControlStrip;
    layOutRow (c.heroes, area);
    const int centre = area.getCentreX(), names = area.getBottom() - nameInset;
    const int line = c.heroes.threshold.getY() - 8 + Strip::bulgeHeightFor (wheelDiameter);
    c.slab.setBounds (Strip::bounds (area, area.getBottom() - line, wheelDiameter));
    c.slab.setBulge (static_cast<float> (centre - area.getX()), wheelDiameter);
    c.attack.alignInColumn ({ centre - 308, 0, 110, 0 }, names - staple::mainPanel::wheelSideCentreToLabel, names);
    c.release.alignInColumn ({ centre + 198, 0, 110, 0 }, names - staple::mainPanel::wheelSideCentreToLabel, names);
    c.hold.setBounds (c.release.knob().getBounds());
}

inline void configureRow (MainControls controls, staple::RangeRing& ring, juce::RangedAudioParameter& hysteresis)
{
    auto& threshold = controls.threshold;
    auto& depth = controls.depth;
    threshold.setLook (staple::Knob::Look::refined);
    depth.knob().setLook (staple::Knob::Look::refined);
    depth.knob().spokenValue = depthText;
    depth.knob().setNumericFace (depthText);
    depth.setHint ("Set the maximum attenuation in Gate or Duck mode.");
    staple::useUnitEntry (threshold.knob(), "dB");
    staple::useUnitEntry (ring, "dB");
    // Depth is stored as a positive attenuation and displayed as a cut.
    staple::useUnitEntry (depth.knob(), "dB");
    depth.knob().parseTypedValue = [parse = depth.knob().parseTypedValue] (const juce::String& text) -> std::optional<double> {
        if (auto value = parse (text)) return std::abs (*value);
        return {};
    };
    staple::setHelp (threshold.knob(), "Set the opening level. Drag the outer ring to adjust hysteresis.", "Gate Threshold");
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

// Depth is grabbed at the right edge, beyond the centre bulge. Leave room
// for its caption and hit target while retaining the full -50 dB position.
inline constexpr float depthFloorFromBottom = 16.0f;

struct MeterBounds
{
    juce::Rectangle<int> reduction, output;
};

// The graph fades behind the bell. Stop both meters at the slab and keep
// all three guide hit areas on exactly the same scale as the traces.
inline MeterBounds layOutGraph (juce::Rectangle<int> area, const staple::ControlStrip& slab, juce::Component& graph,
                               ThresholdLine& open, CloseLine& close, DepthLine& floor, staple::EnvelopeInset& timing)
{
    namespace layout = staple::tokens::layout;
    constexpr int width = layout::meterWidth, gap = layout::gap;
    auto plot = area.withBottom (staple::ControlStrip::displayBottom (slab.getBounds(), wheelDiameter));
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
