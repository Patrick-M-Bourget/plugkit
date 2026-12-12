// The Level and Gain Reduction Graph (LevelGraph): what it takes from the editor's level history and what it draws,
// read through its test model (LevelGraph::drawnAt) and its pixels. Lifted in part from comp1's
// tests/plugin/LevelGraphTest.cpp (comp1 at 754016a), with records played into the history in place of comp1's audio.

#include "TestProcessor.h"
#include "plugkit/RunGrid.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/LevelGraph.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::ui::LevelGraph;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;

namespace
{

// A plugin's level record: its levels, its Gain Reduction, and a second stage's the graph doesn't show.
struct Record
{
    double inputDb = -150.0, outputDb = -150.0, gainReductionDb = 0.0, otherGainReductionDb = 0.0;
};

// A plugin's processor as the level history reads it: what a test plays waits until it is read, up to capacity
// records, the rest dropped.
class GraphProcessor final : public plugkit::test::TestProcessor, public LevelHistorySource<Record>
{
public:
    static constexpr int capacity = 4096;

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

// The editor: the window the editor shell draws the background over, and in it the graph.
class GraphEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit GraphEditor (GraphProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          graph (history, &Record::inputDb, &Record::outputDb, &Record::gainReductionDb, p, p.globalBypass())
    {
        addAndMakeVisible (window);
        window.addAndMakeVisible (graph);
        setSize (800, 400);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    LevelHistory<Record>& levelHistory() { return history; }
    LevelGraph& levelGraph() { return graph; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override
    {
        window.setBounds (getLocalBounds());
        graph.setBounds (getLocalBounds().reduced (40, 20));
    }

private:
    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    juce::Component window;
    LevelGraph graph;
};

juce::AudioProcessorEditor* GraphProcessor::createEditor() { return new GraphEditor (*this); }

struct Host : harness::OpenEditor<GraphProcessor>
{
    GraphEditor& editorOf() { return dynamic_cast<GraphEditor&> (*editor); }
    LevelGraph& graph() { return editorOf().levelGraph(); }

    // Plays records a chunk at a time, waiting after each until the graph has taken them all, so none is dropped.
    void feed (const Record& record, int runs)
    {
        for (int done = 0; done < runs; done += GraphProcessor::capacity)
        {
            const int now = std::min (GraphProcessor::capacity, runs - done);
            const auto expected = graph().recordsTaken() + static_cast<std::uint64_t> (now);
            processor.play (record, now);
            REQUIRE (settleUntil ([&] { return graph().recordsTaken() >= expected; }));
            REQUIRE (graph().recordsTaken() == expected);
        }
    }
    // How many records seconds of audio make at the sample rate.
    static int runsIn (double seconds, double sampleRate) { return static_cast<int> (std::lround (seconds * sampleRate / plugkit::runSamples)); }
    // How long ago a record runs records before the newest was, at the sample rate, a hair over so its column is the
    // one it falls in.
    static double secondsAgo (int runs, double sampleRate) { return (runs + 1.0e-6) * plugkit::runSamples / sampleRate; }
    void setGlobalBypass (bool on) { parameter (plugkit::test::TestProcessor::globalBypassId).setValueNotifyingHost (on ? 1.0f : 0.0f); }
};

// A subscriber that keeps every record handed to it.
struct Recorder final : LevelHistory<Record>::Subscriber
{
    std::vector<Record> records;
    void levelsRead (std::span<const Record> read) override { records.insert (records.end(), read.begin(), read.end()); }
};

} // namespace

TEST_CASE ("The Level and Gain Reduction Graph takes every record played, in order, alongside the other subscribers")
{
    Host host;
    Recorder recorder;
    host.editorOf().levelHistory().subscribe (recorder);
    for (int k = 0; k < 40; ++k)
        host.processor.play ({ .inputDb = -static_cast<double> (k), .outputDb = -2.0 * k, .gainReductionDb = 0.5 * k, .otherGainReductionDb = 9.0 });
    REQUIRE (host.settleUntil ([&] { return host.graph().recordsTaken() >= 40; }));
    CHECK (host.graph().recordsTaken() == 40);
    REQUIRE (host.graph().recordsHeld() == 40);
    REQUIRE (recorder.records.size() == 40);
    for (int ago = 0; ago < 40; ++ago)
    {
        CAPTURE (ago);
        const int k = 39 - ago;
        const auto levels = host.graph().levelsAgo (ago);
        CHECK_THAT (levels.inputDb, WithinAbs (-k, 1.0e-6));
        CHECK_THAT (levels.outputDb, WithinAbs (-2.0 * k, 1.0e-6));
        CHECK_THAT (levels.gainReductionDb, WithinAbs (0.5 * k, 1.0e-6));
    }
    host.editorOf().levelHistory().unsubscribe (recorder);
}

TEST_CASE ("The Level and Gain Reduction Graph shows the newest record at its right edge, and a record t seconds ago t seconds from it, over a 5 s span at any sample rate")
{
    const double rate = GENERATE (44100.0, 96000.0, 192000.0);
    CAPTURE (rate);
    Host host;
    host.processor.setRateAndBufferSizeDetails (rate, 512);
    // A marker, then quiet for about 2 s: the marker is drawn that long from the right edge, and nowhere else.
    const int quiet = Host::runsIn (2.0, rate);
    host.feed ({ .inputDb = -50.0 }, Host::runsIn (1.0, rate));
    host.feed ({ .inputDb = -6.0, .outputDb = -9.0, .gainReductionDb = 12.0 }, 1);
    host.feed ({ .inputDb = -50.0 }, quiet);
    auto& graph = host.graph();
    const double ago = Host::secondsAgo (quiet, rate);
    CHECK_THAT (graph.columnSeconds(), WithinAbs (LevelGraph::spanSeconds / graph.getWidth(), 1.0e-12));
    CHECK_THAT (graph.drawnAt (0.0).inputDb, WithinAbs (-50.0, 1.0e-6));
    const auto marker = graph.drawnAt (ago);
    CHECK_THAT (marker.inputDb, WithinAbs (-6.0, 1.0e-6));
    CHECK_THAT (marker.outputDb, WithinAbs (-9.0, 1.0e-6));
    CHECK_THAT (marker.gainReductionDb, WithinAbs (12.0, 1.0e-6));
    for (const double columns : { -2.0, 2.0 })
    {
        CAPTURE (columns);
        const auto beside = graph.drawnAt (ago + columns * graph.columnSeconds());
        CHECK_THAT (beside.inputDb, WithinAbs (-50.0, 1.0e-6));
        CHECK_THAT (beside.gainReductionDb, WithinAbs (0.0, 1.0e-6));
    }
    // Before the first record, nothing: silence and no Gain Reduction.
    CHECK_THAT (graph.drawnAt (Host::secondsAgo (quiet + Host::runsIn (1.2, rate), rate)).inputDb, WithinAbs (-LevelGraph::scaleDb, 1.0e-12));
    // Once the marker is older than the span, no column shows it.
    host.feed ({ .inputDb = -50.0 }, Host::runsIn (LevelGraph::spanSeconds, rate));
    for (int column = 0; column < graph.getWidth(); ++column)
    {
        const auto drawn = graph.drawnAt ((column + 0.5) * graph.columnSeconds());
        if (drawn.gainReductionDb != 0.0)
            FAIL_CHECK ("Column " << column << " still shows the marker");
    }
}

TEST_CASE ("A one-run transient in quiet records shows in its pixel column at narrow and wide widths")
{
    const int width = GENERATE (200, 1800);
    CAPTURE (width);
    Host host;
    host.editorOf().setSize (width + 80, 400);
    REQUIRE (host.graph().getWidth() == width);
    const double rate = plugkit::ui::assumedSampleRate;
    const int after = Host::runsIn (1.0, rate);
    host.feed ({ .outputDb = -40.0 }, Host::runsIn (1.0, rate));
    host.feed ({ .outputDb = -3.0 }, 1);
    host.feed ({ .outputDb = -40.0 }, after);
    CHECK_THAT (host.graph().drawnAt (Host::secondsAgo (after, rate)).outputDb, WithinAbs (-3.0, 1.0e-6));
    // And in no other column.
    int shown = 0;
    for (int column = 0; column < width; ++column)
        shown += host.graph().drawnAt ((column + 0.5) * host.graph().columnSeconds()).outputDb > -39.0 ? 1 : 0;
    CHECK (shown == 1);
}

TEST_CASE ("The Level and Gain Reduction Graph draws levels from 0 dBFS down to its scale, and Gain Reduction from 0 to its scale")
{
    Host host;
    host.feed ({ .inputDb = 6.0, .outputDb = -150.0, .gainReductionDb = 80.0 }, 4);
    const auto top = host.graph().drawnAt (0.0);
    CHECK_THAT (top.inputDb, WithinAbs (0.0, 1.0e-12));
    CHECK_THAT (top.outputDb, WithinAbs (-LevelGraph::scaleDb, 1.0e-12));
    CHECK_THAT (top.gainReductionDb, WithinAbs (LevelGraph::scaleDb, 1.0e-12));
    // Where nothing has been played yet, the column draws silence and no Gain Reduction.
    const auto empty = host.graph().drawnAt (LevelGraph::spanSeconds - host.graph().columnSeconds());
    CHECK_THAT (empty.inputDb, WithinAbs (-LevelGraph::scaleDb, 1.0e-12));
    CHECK_THAT (empty.gainReductionDb, WithinAbs (0.0, 1.0e-12));
}

TEST_CASE ("With no records the Level and Gain Reduction Graph holds still and asks for no repaint; records again resume it from where it stopped")
{
    Host host;
    host.feed ({ .inputDb = -20.0 }, 100);
    auto& repaints = harness::countRepaintsOf (host.graph());
    host.settle (300);
    CHECK (repaints.count == 0);
    CHECK (host.graph().recordsTaken() == 100);
    host.feed ({ .inputDb = -10.0 }, 10);
    CHECK (repaints.count > 0);
    CHECK (host.graph().recordsHeld() == 110);
    CHECK_THAT (host.graph().levelsAgo (10).inputDb, WithinAbs (-20.0, 1.0e-6));
    host.graph().setCachedComponentImage (nullptr);
}

TEST_CASE ("Resizing the graph and raising the sample rate keep its history and its 5 s span")
{
    Host host;
    host.processor.setRateAndBufferSizeDetails (44100.0, 512);
    host.feed ({ .inputDb = -30.0 }, 1);
    host.feed ({ .inputDb = -50.0 }, Host::runsIn (1.0, 44100.0));
    const int held = host.graph().recordsHeld();
    host.editorOf().setSize (1200, 500);
    host.settle (50);
    CHECK (host.graph().recordsHeld() == held);
    CHECK_THAT (host.graph().drawnAt (Host::secondsAgo (Host::runsIn (1.0, 44100.0), 44100.0)).inputDb, WithinAbs (-30.0, 1.0e-6));
    // At a faster rate the history it holds grows, keeping what it had, oldest to newest.
    host.processor.setRateAndBufferSizeDetails (96000.0, 512);
    host.feed ({ .inputDb = -50.0 }, 1);
    CHECK (host.graph().recordsHeld() == held + 1);
    CHECK_THAT (host.graph().levelsAgo (held).inputDb, WithinAbs (-30.0, 1.0e-6));
    host.feed ({ .inputDb = -50.0 }, Host::runsIn (LevelGraph::spanSeconds, 96000.0));
    CHECK (host.graph().recordsHeld() > Host::runsIn (LevelGraph::spanSeconds, 44100.0) + 2);
}

TEST_CASE ("The Level and Gain Reduction Graph shades its Gain Reduction at 35 % under its full-strength line; under Global Bypass it dims both and keeps the levels as they are")
{
    Host host;
    host.fixTickSeconds (1.0 / 60.0);
    auto& graph = host.graph();
    CHECK_THAT (graph.globalBypassFade(), WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (graph.gainReductionFillAlpha(), WithinAbs (plugkit::ui::gainReductionShadingAlpha, 1.0e-6));
    CHECK_THAT (graph.gainReductionLineAlpha(), WithinAbs (1.0, 1.0e-6));
    // A whole span of steady levels and Gain Reduction, so every column draws the same.
    host.feed ({ .inputDb = -12.0, .outputDb = -18.0, .gainReductionDb = 6.0 }, Host::runsIn (LevelGraph::spanSeconds, plugkit::ui::assumedSampleRate) + 2);
    const auto paintGraph = [&] { return harness::paintImage (graph.getWidth(), graph.getHeight(), [&] (juce::Graphics& g) { graph.paint (g); }); };
    const auto before = paintGraph();

    host.setGlobalBypass (true);
    REQUIRE (host.settleUntil ([&] { return graph.globalBypassFade() >= 1.0f; }));
    const float scale = plugkit::ui::GlobalBypassFade::scale;
    CHECK_THAT (graph.gainReductionFillAlpha(), WithinAbs (plugkit::ui::gainReductionShadingAlpha * scale, 1.0e-6));
    CHECK_THAT (graph.gainReductionLineAlpha(), WithinAbs (scale, 1.0e-6));
    CHECK_THAT (graph.drawnAt (0.0).inputDb, WithinAbs (-12.0, 1.0e-6));
    CHECK_THAT (graph.drawnAt (0.0).outputDb, WithinAbs (-18.0, 1.0e-6));
    CHECK_THAT (graph.drawnAt (0.0).gainReductionDb, WithinAbs (6.0, 1.0e-6));
    const auto after = paintGraph();
    // Mid-graph, inside the 6 dB of Gain Reduction hanging from the top, the drawing is fainter; inside the Input
    // Level's fill, off the grid lines, it is as it was.
    const int x = graph.getWidth() / 2;
    const auto yDown = [&] (double db) { return static_cast<int> (db / LevelGraph::scaleDb * graph.getHeight()); };
    CHECK (before.getPixelAt (x, yDown (3.5)) != after.getPixelAt (x, yDown (3.5)));
    CHECK (before.getPixelAt (x, yDown (27.5)) == after.getPixelAt (x, yDown (27.5)));

    // Off again, it fades back.
    host.setGlobalBypass (false);
    REQUIRE (host.settleUntil ([&] { return graph.globalBypassFade() <= 0.0f; }));
    CHECK_THAT (graph.gainReductionLineAlpha(), WithinAbs (1.0, 1.0e-6));
}

TEST_CASE ("An editor opened under Global Bypass shows the graph's Gain Reduction dimmed at once")
{
    Host host;
    host.editor.reset();
    host.setGlobalBypass (true);
    host.editor.reset (host.processor.createEditor());
    host.editor->addToDesktop (0);
    host.editor->setVisible (true);
    CHECK_THAT (host.graph().globalBypassFade(), WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (host.graph().gainReductionLineAlpha(), WithinAbs (plugkit::ui::GlobalBypassFade::scale, 1.0e-6));
}

TEST_CASE ("A screen reader finds the Level and Gain Reduction Graph as a read-only image read with the latest levels; it is no stop for Tab and takes no mouse")
{
    Host host;
    auto& graph = host.showing<LevelGraph> ("Level and Gain Reduction Graph");
    CHECK (graph.getName() == "Level");
    CHECK_FALSE (graph.getWantsKeyboardFocus());
    bool clicksSelf = true, clicksChildren = true;
    graph.getInterceptsMouseClicks (clicksSelf, clicksChildren);
    CHECK_FALSE (clicksSelf);
    const auto level = [] (double db) { return plugkit::ui::valueText::signedDb (db, { .decimals = 1, .unit = false }) + " dBFS"; };
    const double silence = -std::numeric_limits<double>::infinity();
    CHECK (graph.valueText() == "Input Level " + level (silence) + ", Output Level " + level (silence) + ", Gain Reduction 0.0 dB");
    host.feed ({ .inputDb = -12.04, .outputDb = -3.0, .gainReductionDb = 6.26 }, 1);
    CHECK (graph.valueText() == "Input Level " + level (-12.04) + ", Output Level " + level (-3.0) + ", Gain Reduction 6.3 dB");
    CHECK (graph.valueText().contains ("12.0 dBFS"));
}

// Renders the graph for checking by hand against comp1's expanded-level-graph screens (harness::writeSnapshot), on
// records made as comp1's scene makes them: a compressor at -30 dB and 4:1 with a hard knee, a 10 ms Attack and a
// 100 ms Release, on a tone stepping from -50 dBFS up to -10 dBFS and back, then a burst train of a 50 ms period
// between the two; then the same graph faded into Global Bypass.
TEST_CASE ("Level and Gain Reduction Graph snapshots: a compressed tone stepping up and down, a burst train, and under Global Bypass", "[.screens]")
{
    Host host;
    constexpr double rate = plugkit::ui::assumedSampleRate, runSeconds = plugkit::runSamples / rate;
    const double attack = std::exp (-runSeconds / 0.010), release = std::exp (-runSeconds / 0.100);
    constexpr double loudDb = -10.0, quietDb = -50.0;
    constexpr int period = 2400 / plugkit::runSamples; // 50 ms at 48 kHz, in runs
    double gainReductionDb = 0.0;
    std::vector<Record> records;
    const auto playFor = [&] (double seconds, auto&& inputDbAt) {
        const int runs = Host::runsIn (seconds, rate);
        for (int run = 0; run < runs; ++run)
        {
            const double inputDb = inputDbAt (run);
            const double target = std::max (0.0, (inputDb + 30.0) * 0.75);
            gainReductionDb = target + (gainReductionDb - target) * (target > gainReductionDb ? attack : release);
            records.push_back ({ .inputDb = inputDb, .outputDb = inputDb - gainReductionDb, .gainReductionDb = gainReductionDb });
        }
    };
    const auto steady = [] (double db) { return [db] (int) { return db; }; };
    playFor (0.4, steady (quietDb));
    playFor (1.6, steady (loudDb));
    playFor (0.6, steady (quietDb));
    playFor (2.4, [] (int run) { return run % period < period / 2 ? loudDb : quietDb; });

    auto& graph = host.graph();
    for (std::size_t done = 0; done < records.size(); done += GraphProcessor::capacity)
    {
        const auto now = std::min (records.size() - done, static_cast<std::size_t> (GraphProcessor::capacity));
        const auto expected = graph.recordsTaken() + now;
        for (std::size_t i = 0; i < now; ++i)
            host.processor.play (records[done + i]);
        REQUIRE (host.settleUntil ([&] { return graph.recordsTaken() >= expected; }));
    }
    harness::writeSnapshot (*host.editor, "level-graph", {}, 1.0f);

    // With no more records the graph holds still while it fades into Global Bypass.
    host.setGlobalBypass (true);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (graph.globalBypassFade(), 1.0f); }));
    harness::writeSnapshot (*host.editor, "level-graph-global-bypass", {}, 1.0f);
}
