#include "EditorStudies.h"
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#endif

#include "CompressorPreview.h"
#include "GatePreview.h"
#include "plugkit/ui/CompressorControls.h"
#include "plugkit/ui/GateControls.h"
#include "plugkit/ui/GainReductionMeter.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/DetectorActions.h"
#include "plugkit/ui/TimingResponseInset.h"
#include "plugkit/ui/TransferCurveGraph.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/EnvelopeInset.h"
#include "plugkit/ui/staple/controls/HeroControl.h"
#include "plugkit/ui/staple/controls/HeroRow.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/LevelRing.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/staple/controls/PowerToggle.h"
#include "plugkit/ui/staple/controls/RangeRing.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <cmath>

namespace gallery::catalogue
{
staple::HeroControl& heroDial (PageContext& page, Specimen& s, const char* id, const char* name, staple::Icon icon, float diameter = t::knob::gain)
{
    auto& hero = s.make<staple::HeroControl> (name, name, diameter);
    refine (hero.knob(), icon);
    hero.knob().setTitle (name);
    s.make<Attachment> (page.parameter (id), hero.knob());
    return hero;
}

staple::EnvelopeInset& gateEnvelope (Specimen& s, PageContext& page)
{
    auto& attack = page.parameter ("attack");
    auto& hold = page.parameter ("hold");
    auto& release = page.parameter ("release");
    const auto& rise = attack.getNormalisableRange();
    const auto& fall = release.getNormalisableRange();
    const auto travel = plugkit::ui::gate::timingTravel (rise.start, rise.end, hold.getNormalisableRange().end, fall.start, fall.end);
    return s.make<staple::EnvelopeInset> (plugkit::ui::gate::timingParts (attack, hold, release, travel));
}

plugkit::ui::gate::MainControls gateRow (PageContext& page, Specimen& s, plugkit::ui::ThresholdLine* open = nullptr,
                          plugkit::ui::CloseLine* close = nullptr, plugkit::ui::DepthLine* floor = nullptr)
{
    namespace gate = plugkit::ui::gate;
    auto& threshold = s.make<staple::Wheel> (page.parameter ("threshold"), "Threshold", gate::wheelDiameter, gate::thresholdText);
    auto& offset = page.parameter ("hysteresis");
    auto& ring = s.make<staple::RangeRing> (threshold.knob(), "Hysteresis");
    s.make<Attachment> (offset, ring);
    auto& depth = heroDial (page, s, "range", "Depth", staple::Icon::distance, gate::heroDiameter);
    using namespace plugkit::ui;
    auto& strength = page.parameter ("gate_strength");
    auto& response = s.make<gate::Response> (strength, page.parameter ("gate_knee"),
                                             page.parameter ("gate_mode"), [] (double v) {
        return valueText::ratio (v >= 1 ? std::numeric_limits<double>::infinity() : 1.0 / (1.0 - v));
    });
    // The study stores 1 - 1/ratio so preset data never contains infinity.
    response.hero.knob().parseTypedValue = [] (const juce::String& text) -> std::optional<double> {
        if (auto ratio = staple::parseValue (text, ":1")) return 1.0 - 1.0 / std::max (1.5, *ratio);
        return {};
    };
    gate::MainControls row { response.hero, threshold, depth };
    plugkit::ui::gate::configureRow (row, ring, offset);
    if (open && close && floor)
        plugkit::ui::gate::linkGuides (threshold.knob(), depth.knob(), *open, *close, *floor);
    return row;
}

void gatePanel (PageContext& page, Specimen& s, staple::ControlStrip& slab, plugkit::ui::gate::MainControls heroes, juce::Rectangle<int> area)
{
    using namespace plugkit::ui;
    s.place (slab, {});
    s.place (heroes.ratio, {});
    s.place (heroes.threshold, {});
    s.place (heroes.depth, {});
    auto place = [&s] (auto& item) -> auto& { s.place (item, {}); return item; };
    auto dial = [&] (const char* id, const char* label) -> auto& {
        return place (s.make<staple::LabelledKnob> (page.parameter (id), label, gate::sideDiameter, gate::timeText));
    };
    auto& attack = dial ("attack", "Attack");
    auto& release = dial ("release", "Release");
    auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("hold"));
    gate::PanelControls group { slab, heroes, attack, release, hold };
    gate::configurePanel (group);
    gate::layOutPanel (group, area);
    s.setHoverTarget (heroes.threshold.knob());
}

void gatePage (PageContext& page)
{
    {
        using namespace plugkit::ui;
        using Record = LevelGraph::Levels;
        const bool linked = page.hasLiveEditor;
        auto& s = page.add (linked ? "gate1   /   Trigger and timing" : "gate1   /   Gate and Duck study", "LevelGraph + ThresholdLine + DepthLine + CloseLine + EnvelopeInset",
                            linked ? "Linked controls with generated levels. Drag the three guides or shape timing in the inset. In Detector, move a cut to enable it. The live editor above shows the key spectrum."
                                   : "Drag the threshold, closing offset or depth in the graph. Adjust Attack, Hold and Release in the inset. Gate attenuates gaps and Duck attenuates bursts. Key selects the trigger signal. Hold the headphones to audition the key. The Detector study shows the filter curve. The live editor adds the key spectrum.", gate::windowWidth, gate::windowHeight);
        auto& threshold = page.parameter ("threshold");
        auto& depth = s.make<DepthLine> (page.parameter ("range"), threshold);
        auto& close = s.make<CloseLine> (page.parameter ("hysteresis"), threshold, "Hysteresis");
        auto& line = s.make<ThresholdLine> (threshold);

        constexpr int width = gate::windowWidth - shellWidth (0), height = gate::windowHeight - shellHeight (0);
        auto& source = s.make<preview::GateFeed> (page.processor);
        auto& history = s.make<LevelHistory<Record>> (s.stage(), source);
        auto& graph = s.make<LevelGraph> (history, &Record::inputDb, &Record::outputDb, &Record::gainReductionDb,
                                         page.processor, *page.processor.parameterState().getRawParameterValue ("bypass"));
        s.place (graph, {});
        s.place (depth, {});
        s.place (close, {});
        s.place (line, {});
        auto& inset = gateEnvelope (s, page);
        s.place (inset, {});
        const juce::Rectangle<int> area { 0, 0, width, height };
        StudyFrame* frame = nullptr;
        const auto plot = area.withHeight (300);
        auto detectorArea = plot;
        if (linked)
        {
            const auto traces = plot.withTrimmedTop (40);
            graph.setBounds (traces);
            depth.keepFloorAbove (gate::depthFloorFromBottom);
            for (auto* guide : std::initializer_list<juce::Component*> { &line, &depth, &close })
                guide->setBounds (traces);
            inset.setBounds (0, 0, inset.idealWidth(), staple::EnvelopeInset::height);
        }
        else
        {
            auto& slab = s.make<staple::ControlStrip>();
            auto heroes = gateRow (page, s, &line, &close, &depth);
            gatePanel (page, s, slab, heroes, area);
            const auto columns = gate::layOutGraph (area, slab, graph, line, close, depth, inset);
            auto& meter = s.make<GainReductionMeter> (std::make_unique<ShownLevel<Record>> (history, &Record::gainReductionDb, 0.0), "Gate reduction", depth.getMaximum());
            auto& grLabel = s.make<MeterLabel> ("GR");
            s.place (meter, {});
            s.place (grLabel, {});
            grLabel.place (meter, columns.reduction);
            studyMeter (s, columns.output.getRight(), columns.output.getBottom(), source.output, page.parameter ("gate_listen"));
            detectorArea = graph.getBounds().withBottom (slab.getY());
            frame = &mountStudy (page, s, "gate1", &source.output);
        }
        history.tick (0);
        auto& body = frame ? frame->editor.study : s.stage();
        auto& edits = frame ? frame->session.editHistory() : studyEdits (page, s);
        auto& detector = s.make<gate::DetectorControls> (page.processor.parameterState(), edits,
            *page.processor.parameterState().getRawParameterValue ("bypass"), page.parameter ("gate_hp_on"),
            page.parameter ("gate_hp"), page.parameter ("gate_lp_on"), page.parameter ("gate_lp"), page.parameter ("gate_slope"));
        detector.mount (body);
        detector.onListen = [&processor = page.processor] (bool held) { processor.set ("gate_listen", held ? 1.0f : 0.0f); };
        s.make<juce::ParameterAttachment> (page.parameter ("gate_listen"), [&detector] (float active) {
            detector.listen.setToggleState (active > 0.5f, juce::dontSendNotification);
        }).sendInitialUpdate();
        followKeyAvailability (page, s, detector.listen, "gate_key", page.parameter ("gate_listen"));
        detector.change = [&detector, &graph, &depth, &line, &close, &inset] (bool filters) {
            detector.show (filters, { &graph, &depth, &close, &line, &inset });
        };
        detector.change (false);
        detector.layout (detectorArea, inset);
        line.keepPillClearOf (line.getLocalArea (&inset, inset.getLocalBounds()).toFloat());
        if (frame) fitStudy (s, *frame, width, height);
        else fitLinkedStudy (s, width, plot.getHeight());
    }
    {
        auto& s = page.add ("gate1   /   Control panel", "GateControls.h + ControlStrip + Wheel",
                            "Use the Threshold ring for Hysteresis and the Release ring for Hold. Adjust Knee on the Ratio ring in Gate mode.",
                            plugkit::ui::gate::windowWidth - shellWidth (0), 240);
        auto& slab = s.make<staple::ControlStrip>();
        auto heroes = gateRow (page, s);
        gatePanel (page, s, slab, heroes, s.stageBounds());
        if (page.hasLiveEditor)
            fitLinkedStudy (s, s.stageBounds().getWidth(), s.stageBounds().getHeight());
    }
    {
        auto& s = page.add ("EnvelopeInset", controls + "EnvelopeInset.h",
                            "An envelope's rise, hold and fall in a display corner, a handle per part (gate1's Timing inset).", 260, 130);
        auto& inset = gateEnvelope (s, page);
        s.place (inset, { 0, 6, inset.idealWidth(), staple::EnvelopeInset::height });
        s.fitStage();
    }
    {
        auto& s = page.add ("Timing controls", controls + "LabelledKnob.h + ParameterRing.h",
                            "Adjust Hold on the Release ring. Double-click an individual control to restore its default time.", 260, 130);
        auto timingDial = [&] (const char* id, const char* name, int x) -> staple::LabelledKnob& {
            auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), name, plugkit::ui::gate::sideDiameter,
                                                       plugkit::ui::gate::timeText);
            s.place (dial, { x, 6, 110, dial.idealHeight() });
            return dial;
        };
        auto& attack = timingDial ("attack", "Attack", 10);
        auto& release = timingDial ("release", "Release", 140);
        auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("hold"));
        plugkit::ui::gate::configureTiming (attack, release, hold);
        hold.setBounds (release.knob().getBounds());
    }
}

using CompressorState = std::shared_ptr<preview::Compressor>;

staple::IconButton& autoReleaseAction (PageContext& page, Specimen& s)
{
    auto& button = s.make<staple::IconButton> ("Auto Release", staple::Icon::automatic);
    button.setTitle ("Auto Release");
    button.setIconSize (13.0f);
    button.setClickingTogglesState (true);
    staple::setHelp (button, "Auto adapts recovery to the music. Release sets the base time.", "Auto Release");
    s.make<juce::ButtonParameterAttachment> (page.parameter ("auto_release"), button);
    return button;
}

void compressorDetection (PageContext& page, const CompressorState& model)
{
    using namespace plugkit::ui;
    auto& s = page.add ("comp1   /   Detection EQ", "EqDisplay + HoverCard",
                        "Drag a node to activate it over the simulated filtered key. Hover to adjust its values or switch it off.", 632, 268);
    s.keep (model);
    staple::markOverlayLayer (s.stage());
    auto& edit = s.make<eq::BandEditing> (model->bands, model->history);
    auto& display = s.make<eq::EqDisplay> (*model, edit);
    plugkit::ui::detector::configureDisplay (display);
    s.place (display, s.stageBounds());

}

staple::HeroRow& compressorRow (PageContext& page, Specimen& s)
{
    namespace compressor = plugkit::ui::compressor;
    auto& comp = heroDial (page, s, "comp_threshold", "Threshold", staple::Icon::transients, refined::wheelCompact);
    auto& attack = heroDial (page, s, "comp_attack", "Attack", staple::Icon::attack, compressor::plainDiameter);
    auto& release = heroDial (page, s, "comp_release", "Release", staple::Icon::release, compressor::ringDiameter);
    staple::useUnitEntry (attack.knob(), "ms");
    staple::useUnitEntry (release.knob(), "ms");
    auto& hold = s.make<staple::ParameterRing> (release.knob(), page.parameter ("comp_hold"));
    hold.setStyle (staple::ParameterRing::Style::hairline);
    staple::setHelp (hold, "Keep gain reduction steady for this long before release begins.", "Hold");
    release.addRing (hold);
    release.setTopIcons ({ &autoReleaseAction (page, s) });
    auto& row = s.make<staple::HeroRow>();
    comp.knob().setNumericFace ([] (double db) { return juce::String (db, 1) + " dB"; });
    auto& ratio = heroDial (page, s, "ratio", "Ratio", staple::Icon::transients, compressor::ringDiameter);
    ratio.knob().setNumericFace (plugkit::ui::valueText::ratio);
    staple::useUnitEntry (ratio.knob(), ":1");
    auto& knee = s.make<staple::ParameterRing> (ratio.knob(), page.parameter ("knee"));
    knee.setStyle (staple::ParameterRing::Style::hairline);
    ratio.addRing (knee);
    auto& colour = heroDial (page, s, "comp_colour", "Colour", staple::Icon::power, compressor::plainDiameter);
    auto& power = s.make<staple::PowerToggleAttachment> (colour.knob(), page.parameter ("comp_colour_enabled"));
    staple::useUnitEntry (colour.knob(), "%");
    power.activateOnEdit (colour.knob());
    compressor::populateRow (row, false, attack, ratio, comp, release, colour);
    return row;
}

void compressorStudy (PageContext& page)
{
    auto& s = page.add ("comp1   /   Main controls", "comp1 / MainPanel.h",
                        page.hasLiveEditor ? "Lower Threshold for more compression. Set Ratio on the left and Release on the right. Their rings adjust Knee and Hold. Click Colour to compare."
                                           : "Standalone controls. Build with Comp1 for the live engine, metering, Learn and Auto Threshold.", 860, 222);
   #if defined (PLUGKIT_GALLERY_COMP1)
    if (page.liveEditor)
    {
        auto& panel = liveCompPanel (*page.liveEditor, s);
        s.fitControls (panel, panel.getWidth(), [height = panel.getHeight()] { return height; });
        s.setHoverTarget (panel);
        return;
    }
   #endif
    auto& row = compressorRow (page, s);
    s.place (row, { 0, (222 - row.idealHeight()) / 2, 860, row.idealHeight() });
    s.setHoverTarget (row);
}

void compPage (PageContext& page)
{
    using namespace plugkit::ui;
    auto model = std::make_shared<preview::Compressor> (page.processor);
    compressorStudy (page);
    auto& s = page.add ("Transfer curve", "ui/plugkit/ui/TransferCurveGraph.h",
                        "The read-only rings follow the graph. Threshold meters the simulated input. Ratio shows gain reduction from 0 to 24 dB, counterclockwise. Drag the faces to edit.", 530, 350);
    struct Detector final : LevelReading
    {
        explicit Detector (CompressorState state) : model (std::move (state)) {}
        double next (double seconds) override { return model->advance (seconds); }
        CompressorState model;
    };
    auto& bypass = *page.processor.parameterState().getRawParameterValue ("bypass");
    auto& graph = s.make<TransferCurveGraph> ([model] { return model->curve(); },
        std::make_unique<Detector> (model), bypass, [] (const plugkit::dynamics::Curve& curve) {
        return "Threshold " + juce::String (curve.thresholdDb, 1) + " dB, ratio " + juce::String (1.0 / curve.inverseRatio, 1)
             + " to 1, knee " + juce::String (curve.kneeDb, 1) + " dB";
    });
    s.place (graph, { 0, 0, 344, 344 });
    int y = 8;
    for (auto [id, label, icon] : { std::tuple { "comp_threshold", "Threshold", staple::Icon::duck },
                                    std::tuple { "ratio", "Ratio", staple::Icon::transients },
                                    std::tuple { "knee", "Knee", staple::Icon::inflate } })
    {
        auto& dial = s.make<staple::LabelledKnob> (page.parameter (id), label, refined::small);
        dial.setLook (staple::Knob::Look::refined, icon);
        if (juce::String (id) != "knee")
        {
            const bool reduction = juce::String (id) == "ratio";
            if (reduction) staple::useUnitEntry (dial.knob(), ":1");
            auto& knob = dial.knob();
            auto& meter = s.make<staple::LevelRing> (knob, page.parameter (reduction ? "reduction_scale" : "comp_threshold"),
                [&graph, reduction] (double) {
                    if (const auto dot = graph.dot())
                        return reduction ? dot->x - dot->y : dot->x;
                    return reduction ? 0.0 : -80.0;
                }, staple::LevelRing::Reading { reduction, reduction ? colour::dynLive : colour::anSc });
            knob.setEndDotsVisible (false);
            knob.setRing (&meter, refined::ringLane + 1.0f, refined::ringOffset);
        }
        s.place (dial, { 392, y, 150, dial.idealHeight() });
        y += 112;
    }
    auto& timing = page.add ("Timing response", "ui/plugkit/ui/TimingResponseInset.h",
                             "Drag Attack or Release horizontally. Hold Shift for fine control. Each half shows gain reduction on its own logarithmic time axis.", 406, 204);
    auto& inset = timing.make<TimingResponseInset>();
    timing.place (inset, timing.stageBounds());
    timing.setHoverTarget (inset.attack);
    for (auto* h : { &inset.attack, &inset.release })
    {
        auto& param = page.parameter (h == &inset.attack ? "comp_attack" : "comp_release");
        timing.make<juce::SliderParameterAttachment> (param, *h);
        h->setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
        h->setArrowSteps (h == &inset.attack ? 0.5 : 5, h == &inset.attack ? 0.05 : 0.5);
    }
    auto refresh = [&inset, &processor = page.processor] {
        // Parameter callbacks may precede the state tree's copy of the new value.
        auto read = [&processor] (const char* id) {
            auto& parameter = processor.parameter (id);
            return parameter.convertFrom0to1 (parameter.getValue());
        };
        std::vector<TimingResponseInset::Sample> rise, recovery;
        const double attack = read ("comp_attack"), release = read ("comp_release"), hold = read ("comp_hold");
        for (int i = 0; i <= 100; ++i)
        {
            const double ms = std::pow (10.0, i * 0.04);
            rise.push_back ({ ms / 10, 12 * (1 - std::exp (-ms / (10 * attack))) });
            recovery.push_back ({ ms, 12 * std::exp (-std::max (0.0, ms - hold) / release) });
        }
        inset.attack.setValue (attack, juce::dontSendNotification);
        inset.release.setValue (release, juce::dontSendNotification);
        inset.setResponse (std::move (rise), std::move (recovery), hold);
    };
    for (auto id : { "comp_attack", "comp_hold", "comp_release" })
        timing.make<juce::ParameterAttachment> (page.parameter (id), [refresh] (float) { refresh(); });
    refresh();
    compressorDetection (page, model);
}
} // namespace gallery::catalogue
