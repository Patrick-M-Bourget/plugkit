// New in plugkit, for limiter1: the Peak History Graph and its Ceiling Line, against plugkit's test processor (its
// Threshold standing in for a limiter's Ceiling), laid out as limiter1 lays them: the line over the graph and a little
// above it, so its pill has room.

#include "TestProcessor.h"
#include "plugkit/RunGrid.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/AssumedSampleRate.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/LimiterDisplay.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using plugkit::ui::CeilingLine;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;
using plugkit::ui::PeakHistoryGraph;
using Half = PeakHistoryGraph::Half;

namespace
{
namespace colour = staple::tokens::colour;

struct Record
{
    double leftOutputDb = -150.0, rightOutputDb = -150.0, leftInputDb = -150.0, rightInputDb = -150.0;
    double reductionDb = 0.0;
};

// A record with no reduction: both channels' peaks at db, before the limiter as after.
Record steady (double db) { return { .leftOutputDb = db, .rightOutputDb = db, .leftInputDb = db, .rightInputDb = db }; }

// The test processor, with a level history that holds what a test plays until it is read.
class PeakProcessor final : public TestProcessor, public LevelHistorySource<Record>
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
    juce::RangedAudioParameter& parameterOf (const char* id) { return *parameterState().getParameter (id); }

    juce::AudioProcessorEditor* createEditor() override;

private:
    std::vector<Record> pending;
};

// The editor: the graph, and the Ceiling Line over it reaching pillRoom px higher.
class PeakEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    static constexpr int pillRoom = 24;

    explicit PeakEditor (PeakProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          graph (history, &Record::leftOutputDb, &Record::rightOutputDb, &Record::leftInputDb, &Record::rightInputDb, p, p.globalBypass()),
          ceiling (p.parameterOf (TestProcessor::thresholdId))
    {
        addAndMakeVisible (graph);
        addAndMakeVisible (ceiling);
        ceiling.setGraphTop (static_cast<float> (pillRoom));
        setSize (800, 300);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    void resized() override
    {
        const auto area = getLocalBounds().reduced (40, 20);
        ceiling.setBounds (area);
        graph.setBounds (area.withTrimmedTop (pillRoom));
    }

    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    PeakHistoryGraph graph;
    CeilingLine ceiling;
};

juce::AudioProcessorEditor* PeakProcessor::createEditor() { return new PeakEditor (*this); }

constexpr double rate = plugkit::ui::assumedSampleRate;

struct Host : harness::OpenEditor<PeakProcessor>
{
    PeakEditor& editorOf() { return dynamic_cast<PeakEditor&> (*editor); }
    PeakHistoryGraph& graph() { return editorOf().graph; }
    CeilingLine& ceiling() { return editorOf().ceiling; }
    int undoSteps() { return processor.editHistory().undoSteps(); }
    float ceilingDb() { return value (TestProcessor::thresholdId); }

    static int runsIn (double seconds) { return static_cast<int> (std::lround (seconds * rate / plugkit::runSamples)); }

    // Plays records a chunk at a time, waiting after each until the graph has taken them all.
    void feed (const Record& record, int runs)
    {
        for (int done = 0; done < runs; done += PeakProcessor::capacity)
        {
            const int now = std::min (PeakProcessor::capacity, runs - done);
            const auto expected = graph().recordsTaken() + static_cast<std::uint64_t> (now);
            processor.play (record, now);
            REQUIRE (settleUntil ([&] { return graph().recordsTaken() >= expected; }));
        }
    }

    // A press at from, a drag by dy (with Shift if fine) and a release, as one gesture; clicks 2 for a double-click's
    // second press.
    static void drag (juce::Component& c, juce::Point<float> from, float dy, bool fine = false, int clicks = 1)
    {
        const juce::Point<float> to = from.translated (0.0f, dy);
        const auto heldKeys = fine ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)
                                   : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        c.mouseDown (harness::mouseEvent (c, from, heldKeys, from, clicks));
        if (dy != 0.0f)
            c.mouseDrag (harness::mouseEvent (c, to, heldKeys, from, clicks));
        c.mouseUp (harness::mouseEvent (c, to, {}, from, clicks));
    }
};

// Whether the pixel at x, y is near colour and not faint.
bool near (const juce::Image& image, int x, int y, juce::Colour colour)
{
    const auto p = image.getPixelAt (x, y);
    return std::abs (p.getRed() - colour.getRed()) <= 24 && std::abs (p.getGreen() - colour.getGreen()) <= 24
           && std::abs (p.getBlue() - colour.getBlue()) <= 24 && p.getAlpha() > 40;
}

// Whether any pixel of the column x, from y0 to y1, is near colour.
bool columnHas (const juce::Image& image, int x, float y0, float y1, juce::Colour colour)
{
    for (int y = static_cast<int> (std::floor (std::min (y0, y1))); y <= static_cast<int> (std::ceil (std::max (y0, y1))); ++y)
        if (y >= 0 && y < image.getHeight() && near (image, x, y, colour))
            return true;
    return false;
}

juce::Image paintGraph (PeakHistoryGraph& graph)
{
    return harness::paintImage (graph.getWidth(), graph.getHeight(), [&] (juce::Graphics& g) { graph.paint (g); });
}

// The x of the column secondsAgo from the graph's right edge.
int xAgo (const PeakHistoryGraph& graph, double secondsAgo)
{
    const auto plot = graph.plot();
    return static_cast<int> (plot.getRight() - static_cast<float> (secondsAgo / PeakHistoryGraph::spanSeconds) * plot.getWidth());
}

} // namespace

TEST_CASE ("The Peak History Graph mirrors its halves: 0 dBFS towards each outer edge, quieter towards the middle")
{
    const juce::Rectangle<float> bounds { 0.0f, 0.0f, 400.0f, 218.0f };
    const auto plot = PeakHistoryGraph::plotIn (bounds);
    CHECK (plot == juce::Rectangle<float> (PeakHistoryGraph::labelsLeft, 0.0f, 400.0f - PeakHistoryGraph::labelsLeft - PeakHistoryGraph::labelsRight,
                                           218.0f - PeakHistoryGraph::labelsBottom));
    const float half = plot.getHeight() / 2.0f;
    // The top of the scale at each outer edge, its bottom (and anything under it) at the middle.
    CHECK_THAT (PeakHistoryGraph::yOf (PeakHistoryGraph::topDb, plot, Half::left), WithinAbs (plot.getY(), 1.0e-4));
    CHECK_THAT (PeakHistoryGraph::yOf (PeakHistoryGraph::topDb, plot, Half::right), WithinAbs (plot.getBottom(), 1.0e-4));
    CHECK_THAT (PeakHistoryGraph::yOf (PeakHistoryGraph::bottomDb, plot, Half::left), WithinAbs (plot.getCentreY(), 1.0e-4));
    CHECK_THAT (PeakHistoryGraph::yOf (-150.0, plot, Half::right), WithinAbs (plot.getCentreY(), 1.0e-4));
    // 0 dBFS a 3 dB step in from each edge, of 33 dB a half; and every level mirrored about the middle.
    const auto perDb = half / static_cast<float> (PeakHistoryGraph::topDb - PeakHistoryGraph::bottomDb);
    CHECK_THAT (PeakHistoryGraph::yOf (0.0, plot, Half::left), WithinAbs (plot.getY() + 3.0f * perDb, 1.0e-4));
    for (const double db : { 0.0, -1.0, -12.0, -24.0 })
        CHECK_THAT (PeakHistoryGraph::yOf (db, plot, Half::left) + PeakHistoryGraph::yOf (db, plot, Half::right),
                    WithinAbs (plot.getY() + plot.getBottom(), 1.0e-4));
}

TEST_CASE ("The Peak History Graph draws each channel's output peak in its half, and red only where the limiter removed some")
{
    Host host;
    auto& graph = host.graph();
    // A steady -6 dBFS, then half a second where the left channel's peaks of 0 dBFS come out at -1 dBFS while the right
    // passes untouched at -6, then a second of -6 again.
    host.feed (steady (-6.0), Host::runsIn (1.0));
    host.feed ({ .leftOutputDb = -1.0, .rightOutputDb = -6.0, .leftInputDb = 0.0, .rightInputDb = -6.0 }, Host::runsIn (0.5));
    host.feed (steady (-6.0), Host::runsIn (1.0));

    const auto burst = graph.drawnAt (1.25);
    CHECK_THAT (burst.leftOutputDb, WithinAbs (-1.0, 1.0e-6));
    CHECK_THAT (burst.leftInputDb, WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (burst.rightOutputDb, WithinAbs (-6.0, 1.0e-6));
    CHECK_THAT (graph.drawnAt (0.5).leftOutputDb, WithinAbs (-6.0, 1.0e-6));
    CHECK_THAT (graph.drawnAt (0.5).leftInputDb, WithinAbs (-6.0, 1.0e-6));
    // Where nothing has been played yet, nothing.
    CHECK_THAT (graph.drawnAt (PeakHistoryGraph::spanSeconds - 0.1).leftOutputDb, WithinAbs (PeakHistoryGraph::bottomDb, 1.0e-12));

    const auto image = paintGraph (graph);
    const auto plot = graph.plot();
    const int during = xAgo (graph, 1.25), after = xAgo (graph, 0.5);
    const auto y = [&plot] (double db, Half half) { return PeakHistoryGraph::yOf (db, plot, half); };
    // The removed dB: red from -1 out to 0 dBFS in the left channel's half during the burst, and none in the right's.
    CHECK (columnHas (image, during, y (-0.2, Half::left), y (-0.8, Half::left), colour::dynRange));
    CHECK_FALSE (columnHas (image, during, y (0.0, Half::right), y (-30.0, Half::right), colour::dynRange));
    CHECK_FALSE (columnHas (image, after, y (3.0, Half::left), y (-30.0, Half::left), colour::dynRange));
    // The output peak's edge at -6 dBFS in both halves, mirrored, and nothing outside it.
    CHECK (columnHas (image, after, y (-6.0, Half::left) - 1.0f, y (-6.0, Half::left) + 1.0f, colour::curveMain));
    CHECK (columnHas (image, after, y (-6.0, Half::right) - 1.0f, y (-6.0, Half::right) + 1.0f, colour::curveMain));
    CHECK_FALSE (columnHas (image, after, y (2.0, Half::left), y (-4.0, Half::left), colour::curveMain));
    CHECK_FALSE (columnHas (image, after, y (2.0, Half::right), y (-4.0, Half::right), colour::curveMain));
    // Its fill, from the edge in towards the middle.
    CHECK (near (image, after, juce::roundToInt (y (-9.0, Half::left)), colour::curveMain.withAlpha (1.0f)));
    CHECK (near (image, after, juce::roundToInt (y (-9.0, Half::right)), colour::curveMain.withAlpha (1.0f)));

    // Delta: the red alone, with no output peak drawn.
    graph.setDelta (true);
    CHECK (graph.delta());
    const auto delta = paintGraph (graph);
    CHECK (columnHas (delta, during, y (-0.2, Half::left), y (-0.8, Half::left), colour::dynRange));
    for (const int x : { during, after })
        for (const auto half : { Half::left, Half::right })
            CHECK_FALSE (columnHas (delta, x, y (3.0, half), y (-29.0, half), colour::curveMain));
}

TEST_CASE ("Combined, the Peak History Graph draws the louder channel rising from the bottom, and what was taken off hanging from the top")
{
    Host host;
    auto& graph = host.graph();
    graph.setLayout (PeakHistoryGraph::Layout::combined);
    CHECK (graph.layout() == PeakHistoryGraph::Layout::combined);
    // A steady -6 dBFS, then half a second where the left's peaks of 0 dBFS come out at -4, then -6 again.
    host.feed (steady (-6.0), Host::runsIn (1.0));
    host.feed ({ .leftOutputDb = -4.0, .rightOutputDb = -6.0, .leftInputDb = 0.0, .rightInputDb = -6.0 }, Host::runsIn (0.5));
    host.feed (steady (-6.0), Host::runsIn (1.0));

    const auto plot = graph.plot();
    CHECK_THAT (PeakHistoryGraph::yOfCombined (PeakHistoryGraph::bottomDb, plot), WithinAbs (plot.getBottom(), 1.0e-3));
    CHECK_THAT (PeakHistoryGraph::yOfCombined (PeakHistoryGraph::topDb, plot), WithinAbs (plot.getY(), 1.0e-3));

    const auto image = paintGraph (graph);
    const int during = xAgo (graph, 1.25), after = xAgo (graph, 0.5);
    const auto y = [&plot] (double db) { return PeakHistoryGraph::yOfCombined (db, plot); };
    // 4 dB taken off: red from the top down to 4 dB under topDb, during the burst only.
    CHECK (columnHas (image, during, y (PeakHistoryGraph::topDb - 0.5), y (PeakHistoryGraph::topDb - 3.5), colour::dynRange));
    CHECK_FALSE (columnHas (image, after, y (PeakHistoryGraph::topDb), y (-30.0), colour::dynRange));
    // The output's edge at the louder channel's peak.
    CHECK (columnHas (image, during, y (-4.0) - 1.0f, y (-4.0) + 1.0f, colour::curveMain));
    CHECK (columnHas (image, after, y (-6.0) - 1.0f, y (-6.0) + 1.0f, colour::curveMain));
    CHECK_FALSE (columnHas (image, after, y (-1.0), y (-4.5), colour::curveMain));
    CHECK (graph.valueText().startsWith ("Peak"));
}

TEST_CASE ("Combined, the Peak History Graph tags each half-second's deepest reduction of 0.3 dB or more")
{
    Host host;
    auto& graph = host.graph();
    graph.setLayout (PeakHistoryGraph::Layout::combined);
    host.feed (steady (-6.0), Host::runsIn (1.0));
    // A 2.4 dB hit, then a 0.2 dB one that gets no tag, each in its own second.
    host.feed ({ .leftOutputDb = -3.0, .rightOutputDb = -3.0, .leftInputDb = -0.6, .rightInputDb = -3.0 }, 4);
    host.feed (steady (-6.0), Host::runsIn (1.0));
    host.feed ({ .leftOutputDb = -3.0, .rightOutputDb = -3.0, .leftInputDb = -2.8, .rightInputDb = -3.0 }, 4);
    host.feed (steady (-6.0), Host::runsIn (1.0));
    const auto tags = graph.reductionTags();
    REQUIRE (tags.size() == 1);
    CHECK_THAT (tags[0].db, WithinAbs (2.4, 1.0e-4));
    CHECK (PeakHistoryGraph::tagText (tags[0].db) == juce::String::charToString (0x2212) + "2.4");
    // Riding with the audio: further back as more arrives.
    const int before = tags[0].runsAgo;
    host.feed (steady (-6.0), 32);
    REQUIRE (graph.reductionTags().size() == 1);
    CHECK (graph.reductionTags()[0].runsAgo == before + 32);

    // Two hits in the same half-second get one tag, the deeper.
    host.feed ({ .leftOutputDb = -3.0, .rightOutputDb = -3.0, .leftInputDb = -2.0, .rightInputDb = -3.0 }, 2);
    host.feed ({ .leftOutputDb = -3.0, .rightOutputDb = -3.0, .leftInputDb = 0.0, .rightInputDb = -3.0 }, 2);
    const auto newest = graph.reductionTags();
    REQUIRE (newest.size() >= 2);
    CHECK_THAT (newest[0].db, WithinAbs (3.0, 1.0e-4));
}

TEST_CASE ("Combined, the Peak History Graph draws its loudness line in orange where the records carry a loudness")
{
    Host host;
    auto& graph = host.graph();
    graph.setLayout (PeakHistoryGraph::Layout::combined);
    double lufs = -12.0;
    graph.setLoudnessLine ([&lufs] { return lufs; });
    CHECK (graph.hasLoudnessLine());
    host.feed (steady (-6.0), Host::runsIn (1.0));
    CHECK_THAT (graph.loudnessAgo (0), WithinAbs (-12.0, 1.0e-4));
    const auto image = paintGraph (graph);
    const auto plot = graph.plot();
    const int x = xAgo (graph, 0.5);
    const float at = PeakHistoryGraph::yOfCombined (-12.0, plot);
    CHECK (columnHas (image, x, at - 1.5f, at + 1.5f, colour::loudnessLine));
}

TEST_CASE ("The Peak History Graph takes measured GR over peak differences, including zero and Delta")
{
    Host host;
    PeakHistoryGraph measured (host.editorOf().history, &Record::leftOutputDb, &Record::rightOutputDb,
                               &Record::leftInputDb, &Record::rightInputDb, host.processor, host.processor.globalBypass(), &Record::reductionDb);
    measured.setBounds (host.graph().getBounds());
    measured.setLayout (PeakHistoryGraph::Layout::combined);
    // Output trim or monitoring can attenuate the peak without any limiting.
    host.feed ({ .leftOutputDb = -20.0, .leftInputDb = -2.0 }, Host::runsIn (0.5));
    CHECK (measured.reductionTags().empty());
    CHECK (measured.drawnAt (0.2).gainReductionDb == 0.0);
    CHECK_FALSE (host.graph().reductionTags().empty());

    // A single deep reduction within a screen column survives aggregation.
    measured.setDelta (true);
    host.feed ({ .leftOutputDb = -25.0, .leftInputDb = -1.0, .reductionDb = 6.0 }, 1);
    host.feed ({ .leftOutputDb = -2.0, .leftInputDb = -2.0, .reductionDb = 1.0 }, 4);
    CHECK (measured.drawnAt (0.0).gainReductionDb == 6.0);
    CHECK (measured.valueText().contains ("1.0 dB gain reduction"));
    const auto tags = measured.reductionTags();
    REQUIRE_FALSE (tags.empty());
    CHECK (tags.front().db == 6.0);
    host.feed ({ .leftOutputDb = -25.0, .leftInputDb = -1.0, .reductionDb = 6.0 }, Host::runsIn (1.0));
    const auto image = paintGraph (measured);
    const auto x = xAgo (measured, 0.3);
    const auto plot = measured.plot();
    CHECK (columnHas (image, x, plot.getCentreY() - 14.0f, plot.getCentreY() - 3.0f, colour::dynRange));
    CHECK_FALSE (columnHas (image, x, plot.getCentreY() + 8.0f, plot.getBottom() - 8.0f, colour::dynRange));
}

TEST_CASE ("Combined Ceiling Line keeps its unit and editable value when the display is off")
{
    Host host;
    auto& line = host.ceiling();
    line.setCombined (true);
    line.setTruePeak (true);
    line.setValue (-1.0, juce::sendNotificationSync);
    host.graph().setSpeed (PeakHistoryGraph::Speed::off);
    CHECK (line.displayedValue().endsWith ("1.0 dBTP"));
    const auto readout = line.pillBounds();
    CHECK (readout.getBottom() <= line.plot().getY());
    CHECK (line.hitTest (juce::roundToInt (readout.getCentreX()), juce::roundToInt (readout.getCentreY())));
    const int before = host.undoSteps();
    Host::drag (line, readout.getCentre(), 0.0f);
    auto* field = harness::findChild<juce::TextEditor> (line);
    REQUIRE (field != nullptr);
    field->setText ("-2 Hz");
    REQUIRE (field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (host.undoSteps() == before);
    REQUIRE (harness::findChild<juce::TextEditor> (line) == field);
    CHECK (field->getTitle().contains ("dBTP"));
    CHECK (field->getHighlightedText() == "-2 Hz");
    CHECK_FALSE (line.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    juce::MouseWheelDetails wheel {};
    wheel.deltaY = 1.0f;
    line.mouseWheelMove (harness::mouseEvent (line, readout.getCentre()), wheel);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-1.0, 1.0e-3));
    CHECK (host.undoSteps() == before);
    field->setText ("-1.25 dBTP");
    REQUIRE (field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (host.undoSteps() == before + 1);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-1.25, 1.0e-3));
    CHECK (line.displayedValue().endsWith ("1.25 dBTP"));
    line.setTruePeak (false);
    CHECK (line.displayedValue().endsWith ("1.25 dBFS"));
    CHECK_FALSE (line.commitTypedText ("-1 dBTP"));
    REQUIRE (line.commitTypedText ("-2 dB"));
    REQUIRE (line.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    field = harness::findChild<juce::TextEditor> (line);
    REQUIRE (field != nullptr);
    field->setText ("-3");
    REQUIRE (field->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_THAT (host.ceilingDb(), WithinAbs (-2.0, 1.0e-3));
    REQUIRE (line.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    line.keyStateChanged (false);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-1.9, 1.0e-3));
    CHECK (line.pillBounds() == readout);
}

TEST_CASE ("Combined Ceiling Line readout drags in one gesture with or without the Level graph")
{
    Host host;
    auto& line = host.ceiling();
    line.setCombined (true);
    line.setValue (-6.0, juce::sendNotificationSync);
    const auto readout = line.pillBounds().getCentre();
    const auto handle = line.handleCentre().roundToInt();
    CHECK (line.hitTest (handle.x, handle.y));
    const auto before = host.undoSteps();
    Host::drag (line, readout, 12.0f);
    REQUIRE (harness::findChild<juce::TextEditor> (line) == nullptr);
    CHECK (host.undoSteps() == before + 1);
    const auto lowered = host.ceilingDb();
    REQUIRE (lowered < -6.0f);

    // VU and Loudness keep the same readout and drag sensitivity. Shift takes
    // four times the distance to reverse the same move, even at a new size.
    line.showLine (false);
    line.setSize (540, 310);
    const auto hiddenHandle = line.handleCentre().roundToInt();
    CHECK_FALSE (line.hitTest (hiddenHandle.x, hiddenHandle.y));
    Host::drag (line, line.pillBounds().getCentre(), -48.0f, true);
    CHECK (harness::findChild<juce::TextEditor> (line) == nullptr);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-6.0, 1.0e-3));
    CHECK (host.undoSteps() == before + 2);
    host.processor.editHistory().undo();
    CHECK_THAT (host.ceilingDb(), WithinAbs (lowered, 1.0e-3));
    Host::drag (line, line.pillBounds().getCentre(), 0.0f);
    CHECK (harness::findChild<juce::TextEditor> (line) != nullptr);
    CHECK (host.undoSteps() == before + 1);
}

TEST_CASE ("Limiter display separates loudness from peak scale and indicates held readings")
{
    Host host;
    PeakHistoryGraph graph (host.editorOf().history, &Record::leftOutputDb, &Record::rightOutputDb,
                            &Record::leftInputDb, &Record::rightInputDb, host.processor, host.processor.globalBypass(), &Record::reductionDb);
    plugkit::ui::LimiterDisplay display (graph, host.processor.parameterOf (TestProcessor::thresholdId),
                                         { [] { return false; }, [] { return false; }, [] { return true; }, [] (bool) {}, [] (bool) {} });
    display.setSize (680, 310);
    const auto statusVisible = [&] {
        const auto bounds = display.views().getBounds().withX (display.views().getRight() + 16).withWidth (110);
        const auto image = display.createComponentSnapshot (bounds);
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt (x, y).getAlpha() > 0) return true;
        return false;
    };
    display.setLoudness (-13.2, -14.2, true);
    CHECK_FALSE (graph.hasLoudnessLine());
    CHECK (graph.getDescription().contains ("13.2 LUFS"));
    CHECK (graph.getDescription().contains ("14.2 LUFS"));
    CHECK (graph.getDescription().contains ("Held"));
    CHECK (statusVisible());
    display.setLoudness (-13.2, -std::numeric_limits<double>::infinity(), false);
    CHECK_FALSE (graph.getDescription().contains ("14.2 LUFS"));
    CHECK_FALSE (graph.getDescription().contains ("inf"));
    CHECK_FALSE (graph.getDescription().contains ("Held"));
    CHECK_FALSE (statusVisible());
    display.setView (1);
    CHECK_FALSE (statusVisible());
}

TEST_CASE ("A combined Ceiling Line is one line, up louder")
{
    Host host;
    auto& line = host.ceiling();
    line.setCombined (true);
    host.graph().setLayout (PeakHistoryGraph::Layout::combined);
    line.setValue (-6.0, juce::sendNotificationSync);
    const auto top = line.lineY (Half::left), bottom = line.lineY (Half::right);
    REQUIRE (top.has_value());
    CHECK_THAT (*top, WithinAbs (*bottom, 1.0e-4));
    CHECK_THAT (*top, WithinAbs (PeakHistoryGraph::yOfCombined (host.ceilingDb(), line.plot()), 1.0e-3));
    const float before = host.ceilingDb();
    Host::drag (line, line.handleCentre(), -20.0f);
    CHECK (host.ceilingDb() > before);
}

TEST_CASE ("A mono Peak History Graph shows its one channel in both halves")
{
    Host host;
    auto& graph = host.graph();
    host.feed ({ .leftOutputDb = -2.0, .rightOutputDb = -150.0, .leftInputDb = 1.0, .rightInputDb = -150.0 }, Host::runsIn (0.5));
    CHECK_THAT (graph.drawnAt (0.2).rightOutputDb, WithinAbs (PeakHistoryGraph::bottomDb, 1.0e-12));
    graph.setMono (true);
    const auto drawn = graph.drawnAt (0.2);
    CHECK_THAT (drawn.rightOutputDb, WithinAbs (-2.0, 1.0e-6));
    CHECK_THAT (drawn.rightInputDb, WithinAbs (1.0, 1.0e-6));
    CHECK (graph.valueText().startsWith ("Peak "));
}

TEST_CASE ("With no records the Peak History Graph holds still and asks for no repaint")
{
    Host host;
    host.feed (steady (-10.0), 100);
    auto& repaints = harness::countRepaintsOf (host.graph());
    host.settle (300);
    CHECK (repaints.count == 0);
    host.feed (steady (-4.0), 10);
    CHECK (repaints.count > 0);
    CHECK (host.graph().recordsHeld() == 110);
    CHECK_THAT (host.graph().peaksAgo (10).leftOutputDb, WithinAbs (-10.0, 1.0e-6));
    host.graph().setCachedComponentImage (nullptr);
}

TEST_CASE ("The Peak History Graph keeps the last five seconds of records, and keeps them in order when the sample rate rises")
{
    SECTION ("a full ring")
    {
        Host host;
        host.feed (steady (-20.0), 1);
        host.feed (steady (-12.0), 15000);
        host.feed (steady (-3.0), 1);
        CHECK (host.graph().recordsHeld() == 15001);
        CHECK_THAT (host.graph().peaksAgo (0).leftOutputDb, WithinAbs (-3.0, 1.0e-6));
        CHECK_THAT (host.graph().peaksAgo (1).leftOutputDb, WithinAbs (-12.0, 1.0e-6));
        // The -20 record is gone, so the oldest record left reads -12.
        CHECK_THAT (host.graph().peaksAgo (15000).leftOutputDb, WithinAbs (-12.0, 1.0e-6));
    }
    SECTION ("a higher rate")
    {
        Host host;
        host.feed (steady (-20.0), 1);
        host.feed (steady (-10.0), 99);
        host.processor.setRateAndBufferSizeDetails (96000.0, 512);
        host.feed (steady (-4.0), 10);
        CHECK (host.graph().recordsHeld() == 110);
        CHECK_THAT (host.graph().peaksAgo (9).leftOutputDb, WithinAbs (-4.0, 1.0e-6));
        CHECK_THAT (host.graph().peaksAgo (10).leftOutputDb, WithinAbs (-10.0, 1.0e-6));
        // The oldest record before the rate change is still the oldest.
        CHECK_THAT (host.graph().peaksAgo (109).leftOutputDb, WithinAbs (-20.0, 1.0e-6));
    }
}

TEST_CASE ("The Peak History Graph never draws less before the limiter than after, and reads silence before any record")
{
    Host host;
    CHECK (host.graph().valueText()
           == juce::String::fromUTF8 ("Left \xe2\x88\x92" "inf dBFS, 0.0 dB removed, Right \xe2\x88\x92" "inf dBFS, 0.0 dB removed"));
    host.feed ({ .leftOutputDb = -3.0, .rightOutputDb = -40.0, .leftInputDb = -6.0, .rightInputDb = -40.0 }, Host::runsIn (0.5));
    const auto drawn = host.graph().drawnAt (0.2);
    CHECK_THAT (drawn.leftOutputDb, WithinAbs (-3.0, 1.0e-6));
    CHECK_THAT (drawn.leftInputDb, WithinAbs (-3.0, 1.0e-6));
    CHECK_THAT (drawn.rightOutputDb, WithinAbs (PeakHistoryGraph::bottomDb, 1.0e-12));
    CHECK_THAT (drawn.rightInputDb, WithinAbs (PeakHistoryGraph::bottomDb, 1.0e-12));
    CHECK (host.graph().valueText()
           == juce::String::fromUTF8 ("Left \xe2\x88\x92" "3.0 dBFS, 0.0 dB removed, Right \xe2\x88\x92" "40.0 dBFS, 0.0 dB removed"));
}

TEST_CASE ("The Ceiling Line sits at the ceiling in both halves, on the graph's own scale, and hides under it")
{
    Host host;
    auto& line = host.ceiling();
    host.set (TestProcessor::thresholdId, -1.0f);
    host.settle();
    // The line's plot is the graph's, in the line's own coordinates.
    CHECK (line.plot() == host.graph().plot().translated (0.0f, static_cast<float> (PeakEditor::pillRoom)));
    const auto plot = line.plot();
    REQUIRE (line.lineY (Half::left).has_value());
    CHECK_THAT (*line.lineY (Half::left), WithinAbs (PeakHistoryGraph::yOf (-1.0, plot, Half::left), 1.0e-4));
    CHECK_THAT (*line.lineY (Half::right), WithinAbs (PeakHistoryGraph::yOf (-1.0, plot, Half::right), 1.0e-4));
    CHECK (line.handleCentre() == juce::Point<float> (plot.getRight() - CeilingLine::handleInset, *line.lineY (Half::left)));
    CHECK (CeilingLine::pillText (-1.0) == juce::String::fromUTF8 ("Ceiling \xc2\xb7 \xe2\x88\x92" "1.0 dB"));
    // Its pill sits above the handle, inside the room left for it.
    const auto pill = line.pillBounds();
    CHECK (pill.getBottom() < line.handleCentre().y - CeilingLine::handleRadius);
    CHECK (pill.getY() >= 0.0f);

    // It takes the mouse on either line and the handle, and not between them.
    const int x = juce::roundToInt (plot.getCentreX());
    CHECK (line.hitTest (x, juce::roundToInt (*line.lineY (Half::left))));
    CHECK (line.hitTest (x, juce::roundToInt (*line.lineY (Half::right))));
    CHECK_FALSE (line.hitTest (x, juce::roundToInt (plot.getCentreY())));

    const auto image = harness::paintImage (line.getWidth(), line.getHeight(), [&] (juce::Graphics& g) { line.paint (g); });
    CHECK (near (image, x, juce::roundToInt (std::floor (*line.lineY (Half::left))), colour::curveMain));
    CHECK (near (image, x, juce::roundToInt (std::floor (*line.lineY (Half::right))), colour::curveMain));
    CHECK_FALSE (near (image, x, juce::roundToInt (plot.getCentreY()), colour::curveMain));

    // Under the graph's scale the line is gone and takes no mouse.
    host.set (TestProcessor::thresholdId, -40.0f);
    host.settle();
    CHECK_FALSE (line.lineY (Half::left).has_value());
    for (int y = 0; y < line.getHeight(); y += 3)
        CHECK_FALSE (line.hitTest (x, y));
}

TEST_CASE ("A Ceiling Line drag is one undo step on the graph's dB scale, outwards louder in either half, Shift a quarter as far")
{
    Host host;
    auto& line = host.ceiling();
    host.set (TestProcessor::thresholdId, -12.0f);
    host.settle();
    const int before = host.undoSteps();
    const auto plot = line.plot();
    const double perPixel = (PeakHistoryGraph::topDb - PeakHistoryGraph::bottomDb) / (plot.getHeight() / 2.0);
    // Up on the top line: louder.
    Host::drag (line, { plot.getCentreX(), *line.lineY (Half::left) }, -20.0f);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-12.0 + 20.0 * perPixel, 1.0e-3));
    CHECK (host.undoSteps() == before + 1);
    // Down on the bottom line: louder too.
    const double at = host.ceilingDb();
    Host::drag (line, { plot.getCentreX(), *line.lineY (Half::right) }, 10.0f);
    CHECK_THAT (host.ceilingDb(), WithinAbs (at + 10.0 * perPixel, 1.0e-3));
    CHECK (host.undoSteps() == before + 2);
    // With Shift a quarter as far: 8 px down on the top line.
    const double then = host.ceilingDb();
    Host::drag (line, line.handleCentre(), 8.0f, true);
    CHECK_THAT (host.ceilingDb(), WithinAbs (then - 2.0 * perPixel, 1.0e-3));
    CHECK (host.undoSteps() == before + 3);
    // Past the top it stops at the parameter's end.
    Host::drag (line, line.handleCentre(), -1000.0f);
    CHECK_THAT (host.ceilingDb(), WithinAbs (0.0, 1.0e-3));
    CHECK (host.undoSteps() == before + 4);
    // The second press of a double-click returns the default; undo takes back the last drag whole.
    Host::drag (line, line.handleCentre(), 0.0f);
    Host::drag (line, line.handleCentre(), 0.0f, false, 2);
    CHECK_THAT (host.ceilingDb(), WithinAbs (-40.0, 1.0e-3));
    host.processor.editHistory().undo();
    CHECK_THAT (host.ceilingDb(), WithinAbs (0.0, 1.0e-3));
}

TEST_CASE ("A screen reader finds the Peak History Graph as a picture read as its latest peaks, and the Ceiling Line as a slider")
{
    Host host;
    host.feed ({ .leftOutputDb = -1.0, .rightOutputDb = -1.5, .leftInputDb = 2.0, .rightInputDb = -1.5 }, 4);
    CHECK (host.graph().valueText()
           == juce::String::fromUTF8 ("Left \xe2\x88\x92" "1.0 dBFS, 3.0 dB removed, Right \xe2\x88\x92" "1.5 dBFS, 0.0 dB removed"));
    auto* graph = host.graph().getAccessibilityHandler();
    REQUIRE (graph != nullptr);
    CHECK (graph->getRole() == juce::AccessibilityRole::image);
    CHECK (graph->getTitle() == "Peak History Graph");
    CHECK (graph->getValueInterface()->getCurrentValueAsString() == host.graph().valueText());
    auto* line = host.ceiling().getAccessibilityHandler();
    REQUIRE (line != nullptr);
    CHECK (line->getRole() == juce::AccessibilityRole::slider);
    CHECK (host.ceiling().getWantsKeyboardFocus());
}

// Renders the graph for checking by hand against limiter1's mockups (harness::writeSnapshot): a master limited to
// -1 dBFS, its left channel's drum hits taking up to 3 dB off, its right a little less; then the same in Delta.
TEST_CASE ("Peak History Graph snapshots: a limited master, and the same in Delta", "[.screens]")
{
    Host host;
    host.set (TestProcessor::thresholdId, -1.0f);
    // At the assumed rate, a run lasts runSeconds: a body wandering around -5 dBFS, a drum hit every 0.48 s reaching
    // past 0 dBFS, and a limiter holding them to -1 dBFS that lets go over 80 ms.
    constexpr double runSeconds = plugkit::runSamples / rate;
    const int runs = Host::runsIn (PeakHistoryGraph::spanSeconds + 0.2);
    const double release = std::exp (-runSeconds / 0.080);
    juce::Random random (7);
    std::vector<Record> records;
    struct Channel
    {
        double phase, extra, walk = 0.0, reduction = 0.0;
    };
    Channel left { 0.0, 0.0 }, right { 1.3, -0.8 };
    for (int run = 0; run < runs; ++run)
    {
        const double t = run * runSeconds;
        const double sinceHit = std::fmod (t, 0.48);
        const auto play = [&] (Channel& c) {
            c.walk = std::clamp (c.walk + 0.12 * (random.nextDouble() - 0.5), -1.5, 1.5);
            const double body = -5.5 + 1.8 * std::sin (juce::MathConstants<double>::twoPi * 0.9 * t + c.phase)
                                + 1.0 * std::sin (juce::MathConstants<double>::twoPi * 3.1 * t) + c.walk;
            const double input = std::max (body, 2.5 + c.extra - 8.7 * sinceHit / 0.035); // falling 8.7 dB each 35 ms
            const double target = std::max (0.0, input + 1.0);
            c.reduction = target > c.reduction ? target : c.reduction * release;
            return std::pair { input - c.reduction, input };
        };
        const auto [leftOut, leftIn] = play (left);
        const auto [rightOut, rightIn] = play (right);
        records.push_back ({ .leftOutputDb = leftOut, .rightOutputDb = rightOut, .leftInputDb = leftIn, .rightInputDb = rightIn });
    }
    auto& graph = host.graph();
    for (std::size_t done = 0; done < records.size(); done += PeakProcessor::capacity)
    {
        const auto now = std::min (records.size() - done, static_cast<std::size_t> (PeakProcessor::capacity));
        const auto expected = graph.recordsTaken() + now;
        for (std::size_t i = 0; i < now; ++i)
            host.processor.play (records[done + i]);
        REQUIRE (host.settleUntil ([&] { return graph.recordsTaken() >= expected; }));
    }
    host.settle();
    harness::writeSnapshot (*host.editor, "peak-history-graph", {}, 1.0f);
    graph.setDelta (true);
    host.settle();
    harness::writeSnapshot (*host.editor, "peak-history-graph-delta", {}, 1.0f);
    // The Ceiling Line lit while its handle is held, with its pill.
    graph.setDelta (false);
    auto& line = host.ceiling();
    const auto handle = line.handleCentre();
    line.mouseDown (harness::mouseEvent (line, handle, juce::ModifierKeys::leftButtonModifier, handle));
    REQUIRE (line.isLit());
    harness::writeSnapshot (*host.editor, "peak-history-graph-ceiling", {}, 1.0f);
    line.mouseUp (harness::mouseEvent (line, handle, {}, handle));
}

TEST_CASE ("The Peak History Graph's speed sets its span, slow holds more, and off holds the picture still")
{
    Host host;
    auto& graph = host.graph();
    CHECK (graph.speed() == PeakHistoryGraph::Speed::medium);
    CHECK (graph.span() == PeakHistoryGraph::spanSeconds);
    graph.setSpeed (PeakHistoryGraph::Speed::fast);
    CHECK (graph.span() == PeakHistoryGraph::fastSpan);
    graph.setSpeed (PeakHistoryGraph::Speed::slow);
    CHECK (graph.span() == PeakHistoryGraph::slowSpan);
    // Slow keeps eight seconds back: a peak 7 s ago still draws.
    host.feed (steady (-3.0), Host::runsIn (1.0));
    host.feed (steady (-24.0), Host::runsIn (7.0));
    CHECK (graph.recordsHeld() >= Host::runsIn (8.0) - 1);
    CHECK_THAT (graph.drawnAt (7.5).leftOutputDb, WithinAbs (-3.0, 0.5));
    // Off: records are not taken and the picture stays; the span is the one it froze at.
    graph.setSpeed (PeakHistoryGraph::Speed::off);
    CHECK (graph.span() == PeakHistoryGraph::slowSpan);
    const auto taken = graph.recordsTaken();
    host.processor.play (steady (-1.0), Host::runsIn (0.5));
    host.settle (200);
    CHECK (graph.recordsTaken() == taken);
    CHECK_THAT (graph.drawnAt (0.1).leftOutputDb, WithinAbs (-24.0, 0.5));
    // Moving again takes records once more.
    graph.setSpeed (PeakHistoryGraph::Speed::medium);
    host.feed (steady (-1.0), Host::runsIn (0.5));
    CHECK (graph.recordsTaken() > taken);
    CHECK (PeakHistoryGraph::speedNames().size() == 4);
}

TEST_CASE ("Footer selector shows the editor choice separately from its label and follows picks")
{
    Host host;
    auto& graph = host.graph();
    plugkit::ui::FooterSelector selector ("Display", PeakHistoryGraph::speedNames(),
                           [&graph] { return static_cast<int> (graph.speed()); },
                           [&graph] (int i) { graph.setSpeed (static_cast<PeakHistoryGraph::Speed> (i)); }, nullptr, "Display Speed");
    auto& chip = selector.chip();
    CHECK (selector.getLabel() == "Display");
    CHECK (chip.getButtonText() == "Medium");
    CHECK (chip.getTitle() == "Display Speed");
    const auto menu = chip.menu();
    CHECK (menu.getNumItems() == 4);
    chip.pick (0);
    CHECK (graph.speed() == PeakHistoryGraph::Speed::fast);
    CHECK (chip.getButtonText() == "Fast");
    chip.pick (9); // out of range: nothing
    CHECK (graph.speed() == PeakHistoryGraph::Speed::fast);
}

TEST_CASE ("Peak History Graph inspection follows the chosen hit until it leaves the plot")
{
    Host host;
    PeakHistoryGraph measured (host.editorOf().history, &Record::leftOutputDb, &Record::rightOutputDb,
                               &Record::leftInputDb, &Record::rightInputDb, host.processor, host.processor.globalBypass(), &Record::reductionDb);
    measured.setBounds (host.graph().getBounds());
    measured.setLayout (PeakHistoryGraph::Layout::combined);
    const auto area = measured.plot();
    const juce::Point<float> at { area.getRight() - 0.5f, area.getCentreY() };
    const auto point = [&] { measured.mouseMove (harness::mouseEvent (measured, at, {})); };
    point();
    CHECK (measured.inspectionText().isEmpty());
    host.feed ({ .leftOutputDb = -40, .rightOutputDb = -37.5, .reductionDb = 14.5 }, 1);
    host.feed ({ .leftOutputDb = -40, .rightOutputDb = -38.0, .reductionDb = 3.0 }, 4);
    point();
    const auto text = measured.inspectionText();
    CHECK (text.contains ("37.5 dBFS"));
    CHECK (text.contains ("GR 14.5 dB"));
    host.feed (steady (-1.0), Host::runsIn (0.3));
    CHECK (measured.inspectionText() == text);
    CHECK_FALSE (paintGraph (measured).isNull());
    measured.setDelta (true);
    CHECK (measured.inspectionText() == "GR 14.5 dB");
    measured.mouseExit (harness::mouseEvent (measured, at, {}));
    CHECK (measured.inspectionText().isEmpty());
    point();
    CHECK (measured.inspectionText() == "GR 0.0 dB");
    host.feed (steady (-4), Host::runsIn (measured.span()));
    CHECK (measured.inspectionText().isEmpty());
}

TEST_CASE ("The Display speed menu ticks only the current choice and each action updates the graph")
{
    Host host;
    auto& graph = host.graph();
    plugkit::ui::FooterSelector selector ("Display", PeakHistoryGraph::speedNames(),
        [&graph] { return static_cast<int> (graph.speed()); },
        [&graph] (int choice) { graph.setSpeed (static_cast<PeakHistoryGraph::Speed> (choice)); }, nullptr, "Display Speed");
    auto& chip = selector.chip();
    const auto names = PeakHistoryGraph::speedNames();
    for (const int target : { 2, 0, 3, 1 })
    {
        const auto menu = chip.menu();
        juce::StringArray ticked;
        std::function<void()> choose;
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        {
            if (it.getItem().isTicked)
                ticked.add (it.getItem().text);
            if (it.getItem().text == names[target])
                choose = it.getItem().action;
        }
        CHECK (ticked == juce::StringArray { names[static_cast<int> (graph.speed())] });
        REQUIRE (choose);
        choose();
        CHECK (static_cast<int> (graph.speed()) == target);
        CHECK (chip.getButtonText() == names[target]);
        chip.pick (-1);
        chip.pick (names.size());
        CHECK (static_cast<int> (graph.speed()) == target);
    }
}
