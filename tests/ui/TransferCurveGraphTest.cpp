// New in plugkit: the Transfer Curve Graph, lifted from comp1's plugin/ (comp1 at 754016a), with comp1's cases from
// tests/plugin/TransferCurveGraphTest.cpp against a test processor, GraphProcessor, in place of comp1's: the curve it
// says it plays is one the test sets, and its Detection Level a record per 16-sample run the test plays, or a reading
// the test sets. The curve and the dot are read through the graph's test model (outputAt, curve, dotDb), and the
// drawing from its pixels. The cases on which curve comp1 plays and what its Engine outputs on a steady level stay in
// comp1.

#include "TestProcessor.h"
#include "plugkit/TransferCurve.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/TransferCurveGraph.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::dynamics::Curve;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;
using plugkit::ui::LevelReading;
using plugkit::ui::TransferCurveGraph;

namespace
{

constexpr double infinity = std::numeric_limits<double>::infinity();

// A compressor's level record: its Detection Level and its Gain Reduction, in dB.
struct Record
{
    double detectionLevelDb = -100.0;
    double gainReductionDb = 0.0;
};

// A compressor's processor as the graph reads it: the curve its Engine plays, which the test sets; its level history,
// what a test plays waiting until it is read, as in an Engine's TapRing; and a Detection Level the test sets outright.
class GraphProcessor final : public plugkit::test::TestProcessor, public LevelHistorySource<Record>
{
public:
    static constexpr int capacity = 512;

    Curve playing { .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = 6.0, .rangeDb = 60.0 };
    double detectionLevelDb = -100.0; // what the set reading reads

    void play (const Record& record, int runs = 1)
    {
        for (int run = 0; run < runs && static_cast<int> (pending.size()) < capacity; ++run)
            pending.push_back (record);
    }

    int readLevels (Record* destination, int maxRecords) override
    {
        const auto n = std::min (static_cast<int> (pending.size()), std::max (maxRecords, 0));
        std::copy_n (pending.begin(), n, destination);
        pending.erase (pending.begin(), pending.begin() + n);
        return n;
    }
    void skipLevels() override { pending.clear(); }
    int levelHistoryCapacity() const override { return capacity; }

    const std::atomic<float>& globalBypass() { return *parameterState().getRawParameterValue (globalBypassId); }

    juce::AudioProcessorEditor* createEditor() override;

private:
    std::vector<Record> pending;
};

// The Detection Level the processor's detectionLevelDb holds, as it is, each tick.
struct SetReading final : LevelReading
{
    explicit SetReading (const double& db) : levelDb (db) {}
    double next (double) override { return levelDb; }
    const double& levelDb;
};

// The settings text the test's plugin reads: Threshold and Knee to one decimal.
juce::String settingsOf (const Curve& curve)
{
    return "Threshold " + juce::String (curve.thresholdDb, 1) + " dB, Knee " + juce::String (curve.kneeDb, 1) + " dB";
}

// Two graphs of the processor's curve, side by side: one with the Detection Level of its level history, one with the
// one it sets.
class GraphEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    static constexpr int size = 240;

    explicit GraphEditor (GraphProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          graph ([&p] { return p.playing; }, history, &Record::detectionLevelDb, p.globalBypass(), settingsOf),
          setGraph ([&p] { return p.playing; }, std::make_unique<SetReading> (p.detectionLevelDb), p.globalBypass(), settingsOf)
    {
        addAndMakeVisible (graph);
        addAndMakeVisible (setGraph);
        setSize (2 * size, size);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override
    {
        auto area = getLocalBounds();
        graph.setBounds (area.removeFromLeft (size));
        setGraph.setBounds (area);
    }

    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    TransferCurveGraph graph, setGraph;
};

juce::AudioProcessorEditor* GraphProcessor::createEditor() { return new GraphEditor (*this); }

struct Graphing : harness::OpenEditor<GraphProcessor>
{
    GraphEditor& graphEditor() { return dynamic_cast<GraphEditor&> (*editor); }
    // The graph with the level history's Detection Level, and the one with the set one.
    TransferCurveGraph& graph() { return graphEditor().graph; }
    TransferCurveGraph& setGraph() { return graphEditor().setGraph; }

    // Plays curve, as an edit sets it, and waits for both graphs to draw from it.
    bool drawsFrom (const Curve& curve)
    {
        processor.playing = curve;
        editorTick().wake(); // as the edit's parameter change wakes it
        return settleUntil ([&] { return isDrawing (graph(), curve) && isDrawing (setGraph(), curve); });
    }

    static bool isDrawing (const TransferCurveGraph& graph, const Curve& curve)
    {
        const auto& drawn = graph.curve();
        return juce::exactlyEqual (drawn.thresholdDb, curve.thresholdDb) && juce::exactlyEqual (drawn.inverseRatio, curve.inverseRatio)
               && juce::exactlyEqual (drawn.kneeDb, curve.kneeDb) && juce::exactlyEqual (drawn.rangeDb, curve.rangeDb);
    }

    // Sets the Detection Level the set graph reads, and waits for it to show (a dot, or none).
    bool setsLevel (double db)
    {
        processor.detectionLevelDb = db;
        editorTick().wake();
        const int from = editorTick().count();
        return settleUntil ([&] { return editorTick().count() >= from + 2; });
    }

    // Reopens the editor, as a host does.
    void reopen()
    {
        editor.reset();
        editor.reset (processor.createEditor());
        editor->addToDesktop (0);
        editor->setVisible (true);
    }

    juce::Image snapshot (TransferCurveGraph& g) { return g.createComponentSnapshot (g.getLocalBounds(), false); }
};

// Notes the rate the editor's tick came at, at every tick: a tick at activeHz lasts one interval, which a test that
// looks between its own waits can miss. With it, whether the graph's dot was drawn then.
struct RateProbe final : plugkit::ui::EditorTick::Client
{
    RateProbe (juce::Component& probed, const plugkit::ui::EditorTick& t, const TransferCurveGraph& g)
        : Client (probed), editorTick (t), graph (g)
    {
    }
    void tick (double) override
    {
        rates.push_back (editorTick.rateHz());
        dotShown.push_back (graph.dotDb().has_value());
    }
    const plugkit::ui::EditorTick& editorTick;
    const TransferCurveGraph& graph;
    std::vector<int> rates;
    std::vector<bool> dotShown;
};

} // namespace

TEST_CASE ("The Transfer Curve Graph draws output as input less the Transfer Curve's Gain Reduction, for every Threshold, Ratio, Knee and Range")
{
    Graphing host;
    for (const double threshold : { -60.0, -30.0, -10.0 })
        for (const double ratio : { 1.0, 2.0, 4.0, infinity })
            for (const double knee : { 0.0, 12.0, 72.0 })
                for (const double range : { 60.0, 10.0 })
                {
                    CAPTURE (threshold, ratio, knee, range);
                    const Curve played { .thresholdDb = threshold, .inverseRatio = 1.0 / ratio, .kneeDb = knee, .rangeDb = range };
                    REQUIRE (host.drawsFrom (played));
                    for (int input = -60; input <= 0; ++input)
                    {
                        CAPTURE (input);
                        CHECK_THAT (host.graph().outputAt (input), WithinAbs (input - plugkit::dynamics::gainReduction (input, played), 0.0));
                    }
                }
}

TEST_CASE ("The Transfer Curve Graph's curve at two hand-checked points: hard and soft knee at -30 dB and 4:1")
{
    Graphing host;
    // 24 dB over Threshold, of which 4:1 takes off 18.
    REQUIRE (host.drawsFrom ({ .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 60.0 }));
    CHECK_THAT (host.graph().outputAt (-6.0), WithinAbs (-24.0, 1.0e-9));
    // At Threshold in the middle of a 12 dB Knee: 3/4 of (6 dB)^2 / 24 dB = 1.125 dB off.
    REQUIRE (host.drawsFrom ({ .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = 12.0, .rangeDb = 60.0 }));
    CHECK_THAT (host.graph().outputAt (-30.0), WithinAbs (-31.125, 1.0e-9));
}

TEST_CASE ("The Transfer Curve Graph draws the curve the plugin plays as it changes, and reads its settings from it")
{
    Graphing host;
    // What the plugin played as the editor opened.
    CHECK (Graphing::isDrawing (host.graph(), host.processor.playing));
    CHECK (host.graph().settingsText() == "Threshold -30.0 dB, Knee 6.0 dB");

    const Curve changed { .thresholdDb = -18.0, .inverseRatio = 0.5, .kneeDb = 12.0, .rangeDb = 20.0 };
    REQUIRE (host.drawsFrom (changed));
    CHECK (host.graph().settingsText() == "Threshold -18.0 dB, Knee 12.0 dB");
    // Read from the curve it draws, whatever the plugin plays next.
    host.processor.playing.thresholdDb = -6.0;
    CHECK (host.graph().settingsText() == "Threshold -18.0 dB, Knee 12.0 dB");
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (host.graph().curve().thresholdDb, -6.0); }));
    CHECK (host.graph().settingsText() == "Threshold -6.0 dB, Knee 12.0 dB");
}

TEST_CASE ("The Transfer Curve Graph's dot sits on the curve at the Detection Level, falls at 20 dB/s when it stops, then isn't drawn")
{
    Graphing host;
    // Ticks of next to no time, so the dot holds where it rose to however many ticks a wait sees.
    host.fixTickSeconds (1.0e-9);
    REQUIRE (host.drawsFrom ({ .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = 6.0, .rangeDb = 60.0 }));
    CHECK_FALSE (host.graph().dotDb().has_value());
    CHECK_FALSE (host.graph().dot().has_value());

    // Another of the record's levels moves no dot.
    host.processor.play ({ .gainReductionDb = 12.0 }, 8);
    host.settle (200);
    CHECK_FALSE (host.graph().dotDb().has_value());

    host.processor.play ({ .detectionLevelDb = -12.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return host.graph().dotDb().has_value(); }));
    CHECK_THAT (*host.graph().dotDb(), WithinAbs (-12.0, 1.0e-6));
    // On the curve: the output it draws at the Detection Level.
    const auto dot = host.graph().dot();
    REQUIRE (dot.has_value());
    CHECK_THAT (dot->x, WithinAbs (*host.graph().dotDb(), 0.0));
    CHECK_THAT (dot->y, WithinAbs (host.graph().outputAt (dot->x), 0.0));

    // Nothing more: each tick falls 20 dB/s * 1/60 s, well short of the bottom of the scale.
    host.fixTickSeconds (1.0 / 60.0);
    const double before = *host.graph().dotDb();
    const int ticks = host.editorTick().count();
    REQUIRE (host.settleUntil ([&] { return host.editorTick().count() >= ticks + 6; }));
    const int fell = host.editorTick().count() - ticks;
    REQUIRE (host.graph().dotDb().has_value());
    CHECK_THAT (*host.graph().dotDb(), WithinAbs (before - 20.0 * fell / 60.0, 1.0e-9));
    // Then gone, at the bottom of the scale.
    CHECK (host.settleUntil ([&] { return ! host.graph().dotDb().has_value(); }));
}

TEST_CASE ("The Transfer Curve Graph's dot isn't drawn at or under the bottom of the scale, and sits at the right edge over 0 dB")
{
    Graphing host;
    REQUIRE (host.setsLevel (-TransferCurveGraph::scaleDb));
    CHECK_FALSE (host.setGraph().dotDb().has_value());
    REQUIRE (host.setsLevel (-80.0));
    CHECK_FALSE (host.setGraph().dotDb().has_value());
    REQUIRE (host.setsLevel (-59.5));
    REQUIRE (host.setGraph().dotDb().has_value());
    CHECK_THAT (*host.setGraph().dotDb(), WithinAbs (-59.5, 1.0e-12));
    REQUIRE (host.setsLevel (6.0));
    REQUIRE (host.setGraph().dotDb().has_value());
    CHECK_THAT (*host.setGraph().dotDb(), WithinAbs (0.0, 0.0));
    CHECK_THAT (host.setGraph().pointAt (*host.setGraph().dotDb(), 0.0).x, WithinAbs (GraphEditor::size, 1.0e-4));

    // From a level history it reads, made with its scale.
    host.processor.play ({ .detectionLevelDb = 6.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return host.graph().dotDb().has_value(); }));
    CHECK (*host.graph().dotDb() <= 0.0);
}

TEST_CASE ("The Transfer Curve Graph's scale runs from -60 dB at the left and bottom to 0 dB at the right and top")
{
    Graphing host;
    auto& graph = host.graph();
    const float size = GraphEditor::size;
    CHECK_THAT (graph.pointAt (-60.0, -60.0).x, WithinAbs (0.0, 1.0e-4));
    CHECK_THAT (graph.pointAt (-60.0, -60.0).y, WithinAbs (size, 1.0e-4));
    CHECK_THAT (graph.pointAt (0.0, 0.0).x, WithinAbs (size, 1.0e-4));
    CHECK_THAT (graph.pointAt (0.0, 0.0).y, WithinAbs (0.0, 1.0e-4));
    CHECK_THAT (graph.pointAt (-15.0, -45.0).x, WithinAbs (0.75 * size, 1.0e-4));
    CHECK_THAT (graph.pointAt (-15.0, -45.0).y, WithinAbs (0.75 * size, 1.0e-4));
}

TEST_CASE ("The Transfer Curve Graph draws its curve as Staple's main curve: an opaque line over faint halos that end 4 px out")
{
    Graphing host;
    REQUIRE (host.drawsFrom ({ .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 60.0 }));
    auto& graph = host.graph();
    REQUIRE (host.settleUntil ([&] { return graph.isShowing(); }));
    // Under Threshold the curve runs at 45 degrees, so a pixel n px straight up from it is n / sqrt 2 px from its centre
    // line. -45 dB is off the grid's 20 dB lines, and the graph paints no background of its own, so a pixel's alpha is the
    // curve's.
    const auto at = graph.pointAt (-45.0, -45.0).roundToInt();
    const auto image = host.snapshot (graph);
    const auto pixel = [&] (int up) { return image.getPixelAt (at.x, at.y - up); };

    // The line, 2.8 px tall at 45 degrees, covers a pixel next to the point wholly, in curveMain.
    juce::Colour core;
    for (int up = -2; up <= 2; ++up)
        if (pixel (up).getAlpha() > core.getAlpha())
            core = pixel (up);
    CHECK (core.getARGB() == staple::tokens::colour::curveMain.getARGB());
    // 3.5 px out: only the outer halo, faint.
    CHECK (static_cast<int> (pixel (5).getAlpha()) > 0);
    CHECK (static_cast<int> (pixel (5).getAlpha()) < 40);
    // 5.7 px out: past the outer halo's 4 px.
    CHECK (static_cast<int> (pixel (8).getAlpha()) == 0);
}

TEST_CASE ("The Transfer Curve Graph draws its dot in anSc, on the curve at the Detection Level")
{
    Graphing host;
    REQUIRE (host.drawsFrom ({ .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 60.0 }));
    auto& graph = host.setGraph();
    REQUIRE (host.settleUntil ([&] { return graph.isShowing(); }));
    // Where the dot would be at -10 dB in: -25 dB out, off the grid's lines.
    const auto at = graph.pointAt (-10.0, graph.outputAt (-10.0)).roundToInt();
    CHECK (host.snapshot (graph).getPixelAt (at.x, at.y).getARGB() != staple::tokens::colour::anSc.getARGB());

    REQUIRE (host.setsLevel (-10.0));
    REQUIRE (graph.dot().has_value());
    CHECK (host.snapshot (graph).getPixelAt (at.x, at.y).getARGB() == staple::tokens::colour::anSc.getARGB());
}

TEST_CASE ("With no audio and no edits the Transfer Curve Graph asks for no repaint; a curve change, the dot and the Global Bypass fade repaint it")
{
    Graphing host;
    host.fixTickSeconds (1.0 / 60.0);
    auto& graph = host.graph();
    REQUIRE (host.settleUntil ([&] { return graph.isShowing(); }));
    host.processor.play ({ .gainReductionDb = 6.0 }, 64);
    host.settle (100);
    auto& repaints = harness::countRepaintsOf (graph);
    host.processor.play ({ .gainReductionDb = 6.0 }, 64);
    host.settle (300);
    CHECK (repaints.count == 0);

    // A curve change.
    auto knee = host.processor.playing;
    knee.kneeDb = 30.0;
    REQUIRE (host.drawsFrom (knee));
    CHECK (repaints.count > 0);

    // The dot moving.
    host.settle (100);
    repaints.count = 0;
    host.processor.play ({ .detectionLevelDb = -20.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return graph.dotDb().has_value(); }));
    CHECK (repaints.count > 0);
    REQUIRE (host.settleUntil ([&] { return ! graph.dotDb().has_value(); }));

    // The Global Bypass fade moving.
    host.settle (100);
    repaints.count = 0;
    host.set (plugkit::test::TestProcessor::globalBypassId, 1.0f);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (graph.globalBypassFade(), 1.0f); }));
    CHECK (repaints.count > 0);
    host.settle (100);
    repaints.count = 0;
    host.settle (300);
    CHECK (repaints.count == 0);
    graph.setCachedComponentImage (nullptr);
}

TEST_CASE ("The Transfer Curve Graph keeps the editor's tick at its active rate while its dot falls, and lets it idle after")
{
    Graphing host;
    host.fixTickSeconds (1.0 / 60.0);
    juce::Component probed;
    RateProbe probe (probed, host.editorTick(), host.graph());
    host.editor->addAndMakeVisible (probed);
    REQUIRE (host.settleUntil ([&] { return host.editorTick().rateHz() == plugkit::ui::EditorTick::idleHz; }));

    host.processor.play ({ .detectionLevelDb = -12.0 }, 4);
    const std::size_t from = probe.rates.size();
    REQUIRE (host.settleUntil ([&] { return host.graph().dotDb().has_value(); }));
    REQUIRE (host.settleUntil ([&] { return ! host.graph().dotDb().has_value(); }));
    // Every tick after the one that read the records, while the dot fell, came at activeHz, though no records arrived.
    const auto shown = static_cast<std::size_t> (std::find (probe.dotShown.begin() + static_cast<std::ptrdiff_t> (from), probe.dotShown.end(), true)
                                                 - probe.dotShown.begin());
    REQUIRE (shown + 2 < probe.rates.size());
    for (std::size_t k = shown + 2; k < probe.rates.size() && probe.dotShown[k]; ++k)
    {
        CAPTURE (k);
        CHECK (probe.rates[k] == plugkit::ui::EditorTick::activeHz);
    }
    const std::size_t gone = probe.rates.size();
    CHECK (host.settleUntil ([&] {
        return std::find (probe.rates.begin() + static_cast<std::ptrdiff_t> (gone), probe.rates.end(), plugkit::ui::EditorTick::idleHz)
               != probe.rates.end();
    }));
    host.editor->removeChildComponent (&probed);
}

TEST_CASE ("Under Global Bypass the Transfer Curve Graph dims its curve and dot to 45 % of their alphas, the grid stays, and a change still moves the curve")
{
    Graphing host;
    REQUIRE (host.drawsFrom ({ .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 60.0 }));
    REQUIRE (host.setsLevel (-10.0));
    auto& graph = host.setGraph();
    REQUIRE (host.settleUntil ([&] { return graph.isShowing(); }));
    CHECK_THAT (graph.globalBypassFade(), WithinAbs (0.0, 0.0));
    CHECK_THAT (graph.curveAlpha(), WithinAbs (1.0, 1.0e-6));
    // The curve at -45 dB in, under Threshold, so -45 dB out: off the grid's 20 dB lines. The graph paints no background
    // of its own, so the curve's alpha is the pixel's. The dot at -10 dB in, -17.5 dB out. A grid line, the -20 dB input
    // one, 20 px down, away from the curve.
    const auto curveAt = graph.pointAt (-45.0, -45.0).roundToInt();
    const auto dotAt = graph.pointAt (-10.0, graph.outputAt (-10.0)).roundToInt();
    const juce::Point<int> gridAt { juce::roundToInt (graph.pointAt (-20.0, 0.0).x), 20 };
    const auto applied = host.snapshot (graph);
    REQUIRE (applied.getPixelAt (gridAt.x, gridAt.y).getAlpha() > 0);

    host.set (plugkit::test::TestProcessor::globalBypassId, 1.0f);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (graph.globalBypassFade(), 1.0f); }));
    CHECK_THAT (graph.curveAlpha(), WithinAbs (0.45, 1.0e-6));
    const auto bypassed = host.snapshot (graph);
    CHECK (static_cast<int> (bypassed.getPixelAt (curveAt.x, curveAt.y).getAlpha()) < static_cast<int> (applied.getPixelAt (curveAt.x, curveAt.y).getAlpha()));
    CHECK (static_cast<int> (bypassed.getPixelAt (dotAt.x, dotAt.y).getAlpha()) < static_cast<int> (applied.getPixelAt (dotAt.x, dotAt.y).getAlpha()));
    CHECK (bypassed.getPixelAt (gridAt.x, gridAt.y).getARGB() == applied.getPixelAt (gridAt.x, gridAt.y).getARGB());

    // Dimmed, not frozen: what the compressor would do still follows the settings.
    REQUIRE (host.drawsFrom ({ .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = 12.0, .rangeDb = 60.0 }));

    host.set (plugkit::test::TestProcessor::globalBypassId, 0.0f);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (graph.globalBypassFade(), 0.0f); }));
    CHECK_THAT (graph.curveAlpha(), WithinAbs (1.0, 1.0e-6));
}

TEST_CASE ("An editor opened under Global Bypass shows the Transfer Curve Graph's curve and dot dimmed at once")
{
    Graphing host;
    host.set (plugkit::test::TestProcessor::globalBypassId, 1.0f);
    host.reopen();
    CHECK_THAT (host.graph().globalBypassFade(), WithinAbs (1.0, 0.0));
    CHECK_THAT (host.graph().curveAlpha(), WithinAbs (0.45, 1.0e-6));
}

TEST_CASE ("The Transfer Curve Graph is named Transfer Curve, has no Tab stop and takes no mouse input")
{
    Graphing host;
    auto& graph = host.graph();
    CHECK (graph.getName() == "Transfer Curve");
    CHECK_FALSE (graph.getWantsKeyboardFocus());
    bool clicks = true, childClicks = true;
    graph.getInterceptsMouseClicks (clicks, childClicks);
    CHECK_FALSE (clicks);
    CHECK_FALSE (childClicks);
}

// Renders the graphs for checking by hand against comp1's inset-transfer-curve screens (harness::writeSnapshot): the
// curve at -30 dB and 4:1 with a hard Knee and a 24 dB one, the left graph with no Detection Level (no dot), the right
// with one set at -20 dB (its dot on the curve).
TEST_CASE ("Transfer Curve Graph snapshots: a hard and a wide Knee", "[.screens]")
{
    Graphing host;
    REQUIRE (host.setsLevel (-20.0));
    for (const auto kneeDb : { 0.0, 24.0 })
    {
        REQUIRE (host.drawsFrom ({ .thresholdDb = -30.0, .inverseRatio = 0.25, .kneeDb = kneeDb, .rangeDb = 60.0 }));
        REQUIRE (host.setGraph().dotDb().has_value());
        harness::writeSnapshot (*host.editor, kneeDb > 0.0 ? "transfer-curve-wide-knee" : "transfer-curve-hard-knee");
    }
}
