// New in plugkit, with the Threshold Line and Depth Line lifted from gate1 (gate1 at 07e2e62): against plugkit's test
// processor's Threshold and Depth (TestProcessor.h), laid over a Level and Gain Reduction Graph as gate1 lays them.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/LevelGraph.h"
#include "plugkit/ui/ThresholdLine.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using plugkit::ui::CloseLine;
using plugkit::ui::DepthLine;
using plugkit::ui::LevelGraph;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;
using plugkit::ui::ThresholdLine;

namespace
{

struct Record
{
    double inputDb = -150.0, outputDb = -150.0, gainReductionDb = 0.0;
};

// The test processor, with a level history that holds what a test plays until it is read.
class LinesProcessor final : public TestProcessor, public LevelHistorySource<Record>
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

// The editor: the graph, a corner inset over it (gate1's Timing inset) and the two lines laid over it with its bounds,
// the Threshold Line keeping its pill clear of the inset.
class LinesEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit LinesEditor (LinesProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          graph (history, &Record::inputDb, &Record::outputDb, &Record::gainReductionDb, p, p.globalBypass()),
          threshold (p.parameterOf (TestProcessor::thresholdId)),
          depth (p.parameterOf (TestProcessor::depthId), p.parameterOf (TestProcessor::thresholdId))
    {
        addAndMakeVisible (graph);
        addAndMakeVisible (inset);
        addAndMakeVisible (depth);
        addAndMakeVisible (threshold);
        inset.setTitle ("Inset");
        setSize (800, 400);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override
    {
        const auto area = getLocalBounds().reduced (40, 20);
        graph.setBounds (area);
        threshold.setBounds (area);
        depth.setBounds (area);
        inset.setBounds (area.getX() + 12, area.getY() + 12, 200, 120);
        threshold.keepPillClearOf (inset.getBounds().translated (-area.getX(), -area.getY()).toFloat());
    }

    struct Inset final : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            g.setColour (staple::tokens::colour::menu.withAlpha (0.9f));
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        }
    };

    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    LevelGraph graph;
    Inset inset;
    ThresholdLine threshold;
    DepthLine depth;
};

juce::AudioProcessorEditor* LinesProcessor::createEditor() { return new LinesEditor (*this); }

struct Host : harness::OpenEditor<LinesProcessor>
{
    LinesEditor& editorOf() { return dynamic_cast<LinesEditor&> (*editor); }
    ThresholdLine& line() { return editorOf().threshold; }
    DepthLine& depth() { return editorOf().depth; }
    int undoSteps() { return processor.editHistory().undoSteps(); }
    float threshold() { return value (TestProcessor::thresholdId); }
    float depthDb() { return value (TestProcessor::depthId); }

    // A press at from on c, a drag by dy (with Shift if fine) and a release, as one gesture; clicks 2 for a double-click's
    // second press.
    static void drag (juce::Component& c, juce::Point<float> from, float dy, bool fine = false, int clicks = 1)
    {
        const juce::Point<float> to = from.translated (0.0f, dy);
        const auto held = fine ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)
                               : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        c.mouseDown (harness::mouseEvent (c, from, held, from, clicks));
        if (dy != 0.0f)
            c.mouseDrag (harness::mouseEvent (c, to, held, from, clicks));
        c.mouseUp (harness::mouseEvent (c, to, {}, from, clicks));
    }
    static void doubleClick (juce::Component& c, juce::Point<float> at)
    {
        drag (c, at, 0.0f);
        drag (c, at, 0.0f, false, 2);
        c.mouseDoubleClick (harness::mouseEvent (c, at, {}, at, 2));
    }
};

// Whether any pixel of the row y, across x0 to x1, is near colour.
bool rowHas (const juce::Image& image, int y, int x0, int x1, juce::Colour colour)
{
    for (int x = x0; x < x1; ++x)
    {
        const auto p = image.getPixelAt (x, y);
        if (std::abs (p.getRed() - colour.getRed()) <= 24 && std::abs (p.getGreen() - colour.getGreen()) <= 24
            && std::abs (p.getBlue() - colour.getBlue()) <= 24 && p.getAlpha() > 40)
            return true;
    }
    return false;
}

} // namespace

TEST_CASE ("The Threshold Line sits where the graph draws that level, at any size, and hides while the value is under the scale")
{
    Host host;
    auto& line = host.line();
    REQUIRE (line.getHeight() == 360);
    CHECK (line.scaleDb() == LevelGraph::scaleDb);
    // -40 dB, two thirds down a 60 dB scale.
    REQUIRE_THAT (host.threshold(), WithinAbs (-40.0, 1.0e-6));
    CHECK_THAT (*line.position(), WithinAbs (2.0 / 3.0, 1.0e-6));
    CHECK_THAT (line.lineY(), WithinAbs (240.0, 1.0e-4));
    CHECK (line.handleCentre() == juce::Point<float> (720.0f - ThresholdLine::handleInset, 240.0f));
    const auto image = harness::paintImage (line.getWidth(), line.getHeight(), [&] (juce::Graphics& g) { line.paint (g); });
    CHECK (rowHas (image, 240, 300, 600, staple::tokens::colour::curveMain));
    CHECK_FALSE (rowHas (image, 200, 300, 600, staple::tokens::colour::curveMain));

    // Wherever the editor makes the graph, the line keeps to the level: -15 dB a quarter of the way down.
    host.set (TestProcessor::thresholdId, -15.0f);
    host.settle();
    host.editor->setSize (500, 200);
    REQUIRE (line.getHeight() == 160);
    CHECK_THAT (line.lineY(), WithinAbs (40.0, 1.0e-4));
    CHECK (line.hitTest (300, 40));
    CHECK (line.hitTest (300, 44));
    CHECK_FALSE (line.hitTest (300, 50));
    CHECK_FALSE (line.hitTest (300, 100));

    // At 0 dB the line keeps inside the top; under the 60 dB scale it is gone and takes no mouse.
    host.set (TestProcessor::thresholdId, 0.0f);
    host.settle();
    CHECK_THAT (line.lineY(), WithinAbs (0.5, 1.0e-4));
    host.set (TestProcessor::thresholdId, -70.0f);
    host.settle();
    CHECK_FALSE (line.position().has_value());
    for (int y = 0; y < line.getHeight(); y += 4)
        CHECK_FALSE (line.hitTest (300, y));
    const auto gone = harness::paintImage (line.getWidth(), line.getHeight(), [&] (juce::Graphics& g) { line.paint (g); });
    for (int y = 0; y < gone.getHeight(); ++y)
        CHECK_FALSE (rowHas (gone, y, 0, gone.getWidth(), staple::tokens::colour::curveMain));
}

TEST_CASE ("A Threshold Line drag is one undo step on the graph's dB scale, Shift a quarter as far; a double-click returns its default")
{
    Host host;
    auto& line = host.line();
    // 360 px for 60 dB: 6 px a dB. A press on the line and a drag 60 px up: 10 dB louder.
    Host::drag (line, { 400.0f, 240.0f }, -60.0f);
    CHECK_THAT (host.threshold(), WithinAbs (-30.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // With Shift, a quarter as far: 24 px down, 1 dB.
    Host::drag (line, { 400.0f, line.lineY() }, 24.0f, true);
    CHECK_THAT (host.threshold(), WithinAbs (-31.0, 1.0e-3));
    CHECK (host.undoSteps() == 2);
    // Past the top it stops at 0 dB.
    Host::drag (line, { 400.0f, line.lineY() }, -1000.0f);
    CHECK_THAT (host.threshold(), WithinAbs (0.0, 1.0e-3));
    CHECK (host.undoSteps() == 3);
    // The second press of a double-click returns -40 dB, in its own gesture; the first, moving nothing, adds no step.
    Host::doubleClick (line, line.handleCentre());
    CHECK_THAT (host.threshold(), WithinAbs (-40.0, 1.0e-3));
    CHECK (host.undoSteps() == 4);
    host.processor.editHistory().undo();
    CHECK_THAT (host.threshold(), WithinAbs (0.0, 1.0e-3));
}

TEST_CASE ("The Threshold Line's arrow keys step it 1 dB, 0.1 dB with Shift, a held key one undo step")
{
    // The keys as the line has them while it has focus: each press, and the release that ends a held key's step.
    Host host;
    auto& line = host.line();
    const auto press = [&line] (const juce::KeyPress& key, int repeats = 1) {
        bool used = true;
        for (int i = 0; i < repeats; ++i)
            used = line.keyPressed (key) && used;
        line.keyStateChanged (false);
        return used;
    };
    CHECK (press (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK_THAT (host.threshold(), WithinAbs (-39.0, 1.0e-3));
    CHECK (press (harness::withShift (juce::KeyPress (juce::KeyPress::downKey))));
    CHECK_THAT (host.threshold(), WithinAbs (-39.1, 1.0e-3));
    CHECK (host.undoSteps() == 2);
    CHECK (press (juce::KeyPress (juce::KeyPress::downKey), 2));
    CHECK_THAT (host.threshold(), WithinAbs (-41.1, 1.0e-3));
    CHECK (host.undoSteps() == 3);
    // Keys other than the arrows are left to the editor.
    CHECK_FALSE (press (juce::KeyPress ('a')));
}

TEST_CASE ("A screen reader finds the Threshold Line and the Depth Line as sliders, titled and read as their parameters")
{
    Host host;
    for (auto* slider : std::initializer_list<juce::Slider*> { &host.line(), &host.depth() })
    {
        auto* handler = slider->getAccessibilityHandler();
        REQUIRE (handler != nullptr);
        CHECK (handler->getRole() == juce::AccessibilityRole::slider);
        CHECK (slider->getWantsKeyboardFocus());
    }
    auto* line = host.line().getAccessibilityHandler();
    CHECK (line->getTitle() == "Threshold");
    CHECK (line->getValueInterface()->getCurrentValueAsString().endsWith ("40.0 dB"));
    line->getValueInterface()->setValue (-22.0);
    CHECK_THAT (host.threshold(), WithinAbs (-22.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    auto* depth = host.depth().getAccessibilityHandler();
    CHECK (depth->getTitle() == "Depth");
    CHECK (depth->getValueInterface()->getCurrentValueAsString().endsWith ("40.0 dB"));
}

TEST_CASE ("The Threshold Line's pill moves right of a covered area while the line passes through it")
{
    Host host;
    auto& line = host.line();
    // The inset covers 12 to 132 px down the graph, 12 to 212 px across.
    host.set (TestProcessor::thresholdId, -10.0f); // 60 px down
    host.settle();
    CHECK (line.pillBounds().getX() == 212.0f + ThresholdLine::pillLeft);
    host.set (TestProcessor::thresholdId, -40.0f); // 240 px down
    host.settle();
    CHECK (line.pillBounds().getX() == ThresholdLine::pillLeft);
    CHECK_THAT (line.pillBounds().getCentreY(), WithinAbs (240.0, 1.0e-4));
    // An empty area keeps it at the left.
    line.keepPillClearOf ({});
    host.set (TestProcessor::thresholdId, -10.0f);
    host.settle();
    CHECK (line.pillBounds().getX() == ThresholdLine::pillLeft);
    CHECK (ThresholdLine::pillText (-10.0) == juce::String::fromUTF8 ("\xe2\x88\x92") + "10.0 dB");
    CHECK (ThresholdLine::pillText (0.0) == "0.0 dB");
}

TEST_CASE ("The Depth Line hangs its floor Depth below the Threshold Line, follows Threshold, and a drag down deepens it as one undo step")
{
    Host host;
    auto& depth = host.depth();
    // Threshold -40 dB, Depth 40 dB: the floor at -80 dB, under the scale, so kept inside the graph's bottom.
    CHECK_THAT (depth.thresholdDb(), WithinAbs (-40.0, 1.0e-6));
    CHECK_THAT (depth.floorY(), WithinAbs (359.5, 1.0e-4));
    host.set (TestProcessor::depthId, 10.0f);
    host.settle();
    CHECK_THAT (depth.floorY(), WithinAbs (300.0, 1.0e-4)); // -50 dB
    // It follows Threshold.
    host.set (TestProcessor::thresholdId, -20.0f);
    host.settle();
    CHECK_THAT (depth.thresholdDb(), WithinAbs (-20.0, 1.0e-6));
    CHECK_THAT (depth.floorY(), WithinAbs (180.0, 1.0e-4)); // -30 dB
    REQUIRE (depth.handleCentre().has_value());
    CHECK (*depth.handleCentre() == juce::Point<float> (720.0f - ThresholdLine::handleInset, 180.0f));

    // A drag of its handle 30 px down: 5 dB deeper, one undo step.
    Host::drag (depth, *depth.handleCentre(), 30.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (15.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // The range handle's area takes the mouse (its caption, hidden at rest, doesn't); a press elsewhere on the graph
    // passes through.
    const auto area = staple::handles::rangeHandleArea (*depth.handleCentre());
    CHECK (depth.hitTest (juce::roundToInt (area.getX() + 1.0f), juce::roundToInt (area.getY() + 1.0f)));
    const auto caption = depth.captionBounds().getCentre();
    CHECK_FALSE (depth.hitTest (juce::roundToInt (caption.x), juce::roundToInt (caption.y)));
    CHECK_FALSE (depth.hitTest (300, 20));
    // A double-click returns 40 dB.
    Host::doubleClick (depth, *depth.handleCentre());
    CHECK_THAT (host.depthDb(), WithinAbs (40.0, 1.0e-3));

    // Kept above 44 px from the bottom, as gate1 keeps it clear of its control slab.
    depth.keepFloorAbove (44.0f);
    CHECK_THAT (depth.floorY(), WithinAbs (316.0, 1.0e-4));
    // With Threshold under the scale, it is gone.
    host.set (TestProcessor::thresholdId, -70.0f);
    host.settle();
    CHECK_FALSE (depth.handleCentre().has_value());
    CHECK_FALSE (depth.hitTest (656, 316));
}

// Pinned at the edges: the pill near 0 dB, a Threshold at the scale's bottom (still drawn), and a fine or stopped Depth drag.
TEST_CASE ("The Threshold and Depth Lines at their edges: the pill near 0 dB, a Threshold at the scale's bottom, a fine or stopped Depth drag")
{
    Host host;
    auto& line = host.line();
    auto& depth = host.depth();
    // The pill reads 0.0 dB for anything in (-0.05, 0), and a true minus past it.
    CHECK (ThresholdLine::pillText (-0.04) == "0.0 dB");
    CHECK (ThresholdLine::pillText (-0.06) == juce::String::fromUTF8 ("\xe2\x88\x92") + "0.1 dB");
    CHECK (ThresholdLine::pillText (6.0) == "6.0 dB");

    // A Threshold at the scale's bottom is still drawn, at the bottom of the graph.
    host.set (TestProcessor::thresholdId, -60.0f);
    host.settle();
    REQUIRE (line.getValue() == -60.0);
    REQUIRE (line.position().has_value());
    CHECK_THAT (*line.position(), WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (line.lineY(), WithinAbs (359.5, 1.0e-4));
    CHECK (depth.handleCentre().has_value());

    // Threshold back to -40 and Depth at its default; a Shift drag moves it a quarter as far.
    host.set (TestProcessor::thresholdId, -40.0f);
    host.settle();
    REQUIRE (host.depthDb() == 40.0);
    Host::drag (depth, *depth.handleCentre(), 24.0f, true);
    CHECK_THAT (host.depthDb(), WithinAbs (41.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // Clamped at the ends: a big drag up stops at 0 dB, and a big drag down at 80 dB.
    Host::drag (depth, *depth.handleCentre(), -1000.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (0.0, 1.0e-3));
    Host::drag (depth, *depth.handleCentre(), 1000.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (80.0, 1.0e-3));
    CHECK (host.undoSteps() == 3);
}

// The floor and its caption kept inside the graph however the Threshold and Depth values land, and its press
// area's exact edges.
TEST_CASE ("The Depth Line keeps its floor and caption inside the graph, hides just under the scale's end, and takes presses only on its handle")
{
    Host host;
    auto& depth = host.depth();
    // Defaults, no set: Threshold -40, Depth 40, the floor at -80 dB, under the graph, so kept at its bottom.
    REQUIRE (depth.handleCentre().has_value());
    CHECK (*depth.handleCentre() == juce::Point<float> (656.0f, 359.5f));
    CHECK (depth.captionBounds() == juce::Rectangle<float> (549.0f, 344.0f, 92.0f, 16.0f));

    // Threshold 0, Depth 0, settled: the floor at the graph's top, its caption just under it.
    host.set (TestProcessor::thresholdId, 0.0f);
    host.set (TestProcessor::depthId, 0.0f);
    host.settle();
    CHECK_THAT (depth.floorY(), WithinAbs (0.5, 1.0e-4));
    CHECK_THAT (depth.captionBounds().getX(), WithinAbs (549.0f, 1.0e-4));
    CHECK_THAT (depth.captionBounds().getY(), WithinAbs (0.0f, 1.0e-4));
    CHECK_THAT (depth.captionBounds().getWidth(), WithinAbs (92.0f, 1.0e-4));
    CHECK_THAT (depth.captionBounds().getHeight(), WithinAbs (16.0f, 1.0e-4));

    // Just under the scale's end, it is gone and takes no mouse.
    host.set (TestProcessor::thresholdId, -60.5f);
    host.settle();
    CHECK_FALSE (depth.handleCentre().has_value());
    CHECK_FALSE (depth.hitTest (656, 359));

    // Threshold -20, Depth 10: the handle at (656, 180); its area takes the mouse, its caption doesn't.
    host.set (TestProcessor::thresholdId, -20.0f);
    host.set (TestProcessor::depthId, 10.0f);
    host.settle();
    CHECK (*depth.handleCentre() == juce::Point<float> (656.0f, 180.0f));
    CHECK (depth.hitTest (647, 167));
    CHECK (depth.hitTest (664, 192));
    CHECK_FALSE (depth.hitTest (646, 180));
    CHECK_FALSE (depth.hitTest (665, 180));
    CHECK_FALSE (depth.hitTest (656, 193));
    CHECK_FALSE (depth.hitTest (656, 166));

    // A keepFloorAbove taller than the graph clamps the floor to the top; back to 0 puts it at the bottom again.
    host.set (TestProcessor::thresholdId, -40.0f);
    host.set (TestProcessor::depthId, 40.0f);
    host.settle();
    depth.keepFloorAbove (400.0f);
    CHECK_THAT (depth.floorY(), WithinAbs (0.5, 1.0e-4));
    depth.keepFloorAbove (0.0f);
    CHECK_THAT (depth.floorY(), WithinAbs (359.5, 1.0e-4));
}

// The disabled line and the right press take nothing, and the caption hides while the line is
// dragged.
TEST_CASE ("A disabled Depth Line and a right press move nothing; its caption hides while dragged")
{
    Host host;
    auto& depth = host.depth();
    host.set (TestProcessor::depthId, 10.0f);
    host.settle();
    REQUIRE (depth.handleCentre().has_value());
    CHECK (*depth.handleCentre() == juce::Point<float> (656.0f, 300.0f));

    // A disabled line takes no drag.
    depth.setEnabled (false);
    Host::drag (depth, *depth.handleCentre(), 30.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (10.0, 1.0e-3));
    CHECK (host.undoSteps() == 0);
    depth.setEnabled (true);

    // A right-button press takes no drag either.
    const auto at = *depth.handleCentre();
    depth.mouseDown (harness::mouseEvent (depth, at, juce::ModifierKeys::rightButtonModifier, at));
    depth.mouseDrag (harness::mouseEvent (depth, at.translated (0.0f, 30.0f), juce::ModifierKeys::rightButtonModifier, at));
    depth.mouseUp (harness::mouseEvent (depth, at.translated (0.0f, 30.0f), {}, at));
    CHECK_THAT (host.depthDb(), WithinAbs (10.0, 1.0e-3));
    CHECK (host.undoSteps() == 0);

    // The caption shows on hover, hides during the drag, and shows again after the release.
    depth.mouseEnter (harness::mouseEvent (depth, at, {}, at));
    CHECK (depth.captionShown());
    depth.mouseDown (harness::mouseEvent (depth, at, juce::ModifierKeys::leftButtonModifier, at));
    CHECK_FALSE (depth.captionShown());
    const auto caption = depth.captionBounds().getCentre();
    CHECK_FALSE (depth.hitTest (juce::roundToInt (caption.x), juce::roundToInt (caption.y)));
    depth.mouseUp (harness::mouseEvent (depth, at, {}, at));
    CHECK (depth.captionShown());
}

TEST_CASE ("The Threshold Line's pill and the Depth Line's caption show only while the pointer is on them; at rest each line draws alone")
{
    // Pat, 2026-12-13: a graph's values show only on hover or drag.
    Host host;
    auto& line = host.line();
    auto& depth = host.depth();
    host.set (TestProcessor::depthId, 10.0f);
    host.settle();
    const auto paintOf = [] (juce::Component& c) { return harness::paintImage (c.getWidth(), c.getHeight(), [&] (juce::Graphics& g) { c.paint (g); }); };
    const auto enter = [] (juce::Component& c, juce::Point<float> at) { c.mouseEnter (harness::mouseEvent (c, at, {}, at)); };
    const auto exit = [] (juce::Component& c, juce::Point<float> at) { c.mouseExit (harness::mouseEvent (c, at, {}, at)); };

    // At rest: no pill, the line runs from the left edge, and the pill's area is no target of its own.
    CHECK_FALSE (line.valueShown());
    const auto pill = line.pillBounds();
    const auto rest = paintOf (line);
    const auto pillRow = juce::roundToInt (pill.getY() + 3.0f); // over the line, inside the pill
    CHECK_FALSE (rowHas (rest, pillRow, juce::roundToInt (pill.getX()) + 4, juce::roundToInt (pill.getRight()) - 4, staple::tokens::colour::curveMain));
    CHECK (rowHas (rest, juce::roundToInt (line.lineY()), 2, juce::roundToInt (pill.getRight()), staple::tokens::colour::curveMain));
    CHECK_FALSE (line.hitTest (juce::roundToInt (pill.getCentreX()), pillRow));
    CHECK_FALSE (depth.captionShown());

    // The pointer on the line: the pill shows, filled curve-main, and takes the mouse.
    const juce::Point<float> onLine { 400.0f, line.lineY() };
    enter (line, onLine);
    CHECK (line.valueShown());
    CHECK (line.hitTest (juce::roundToInt (pill.getCentreX()), pillRow));
    CHECK (rowHas (paintOf (line), pillRow, juce::roundToInt (pill.getX()) + 4, juce::roundToInt (pill.getRight()) - 4, staple::tokens::colour::curveMain));
    exit (line, onLine);
    CHECK_FALSE (line.valueShown());

    // The pointer on the Depth Line's range handle: its caption shows, and takes the mouse; off it, it hides again.
    enter (depth, *depth.handleCentre());
    CHECK (depth.captionShown());
    const auto caption = depth.captionBounds().getCentre();
    CHECK (depth.hitTest (juce::roundToInt (caption.x), juce::roundToInt (caption.y)));
    CHECK_FALSE (line.valueShown());
    exit (depth, *depth.handleCentre());
    CHECK_FALSE (depth.captionShown());
    CHECK_FALSE (line.valueShown());
}

TEST_CASE ("A Threshold Line its owner attaches takes its parameter's range and value but writes nothing; the owner's attachment writes")
{
    Host host;
    host.set (TestProcessor::thresholdId, -24.0f);
    host.settle();
    auto& threshold = host.processor.parameterOf (TestProcessor::thresholdId);
    ThresholdLine line (threshold, LevelGraph::scaleDb, ThresholdLine::Attach::byOwner);
    line.setBounds (0, 0, 720, 360);
    CHECK (line.getMinimum() == threshold.getNormalisableRange().start);
    CHECK (line.getMaximum() == threshold.getNormalisableRange().end);
    CHECK_THAT (line.getValue(), WithinAbs (-24.0, 1.0e-4));
    CHECK (line.getTitle() == "Threshold");

    // A drag moves the line, and the parameter stays.
    const auto at = line.handleCentre();
    Host::drag (line, at, -30.0f);
    CHECK (line.getValue() > -24.0);
    CHECK_THAT (host.threshold(), WithinAbs (-24.0, 1.0e-3));
    CHECK (host.undoSteps() == 0);

    // Attached by its owner, a drag writes it, as one undo step.
    juce::SliderParameterAttachment owners (threshold, line);
    CHECK_THAT (line.getValue(), WithinAbs (-24.0, 1.0e-4));
    Host::drag (line, line.handleCentre(), -30.0f);
    CHECK (host.threshold() > -24.0f);
    CHECK (host.undoSteps() == 1);
}

// The Close Line, against the test processor's Depth as its offset under Threshold (gate1 attaches its Hysteresis), laid
// over the graph after the Threshold Line, as gate1 lays it.
struct CloseHost : Host
{
    CloseHost() : close (processor.parameterOf (TestProcessor::depthId), processor.parameterOf (TestProcessor::thresholdId))
    {
        editorOf().depth.setVisible (false);
        editorOf().addAndMakeVisible (close);
        close.setBounds (editorOf().graph.getBounds());
        settle();
    }
    ~CloseHost() { editorOf().removeChildComponent (&close); }
    CloseLine close;
};

TEST_CASE ("The Close Line hangs its offset below the Threshold Line, follows it, and a drag of its own handle sets only the offset")
{
    CloseHost host;
    auto& close = host.close;
    host.set (TestProcessor::depthId, 6.0f);
    host.settle();
    // Threshold -40 dB, offset 6 dB: the line at -46 dB, 6 px a dB down a 360 px graph; its handle left of Threshold's.
    CHECK_THAT (close.thresholdDb(), WithinAbs (-40.0, 1.0e-6));
    CHECK_THAT (close.lineY(), WithinAbs (276.0, 1.0e-4));
    REQUIRE (close.handleCentre().has_value());
    CHECK (*close.handleCentre() == juce::Point<float> (720.0f - CloseLine::closeInset, 276.0f));
    CHECK (CloseLine::closeInset - ThresholdLine::handleInset >= 2.0f * ThresholdLine::hitRadius);
    CHECK (close.hitTest (300, 276));
    CHECK_FALSE (close.hitTest (300, 240));
    // Drawn dashed in curve-main along its row.
    const auto image = harness::paintImage (close.getWidth(), close.getHeight(), [&] (juce::Graphics& g) { close.paint (g); });
    CHECK (rowHas (image, 276, 20, 200, staple::tokens::colour::curveMain));

    // A drag of its handle 30 px down: 5 dB more, one undo step, Threshold unmoved.
    Host::drag (close, *close.handleCentre(), 30.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (11.0, 1.0e-3));
    CHECK_THAT (host.threshold(), WithinAbs (-40.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // Up past nothing: it stops at the offset's low end, 0 dB.
    Host::drag (close, *close.handleCentre(), -1000.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (0.0, 1.0e-3));
    CHECK (host.undoSteps() == 2);
    // A double-click returns its default.
    Host::doubleClick (close, *close.handleCentre());
    CHECK_THAT (host.depthDb(), WithinAbs (40.0, 1.0e-3));

    // The Threshold Line's drag moves both: the offset stays, the Close Line follows.
    host.set (TestProcessor::depthId, 6.0f);
    host.settle();
    Host::drag (host.line(), host.line().handleCentre(), -60.0f);
    host.settle();
    CHECK_THAT (host.threshold(), WithinAbs (-30.0, 1.0e-3));
    CHECK_THAT (host.depthDb(), WithinAbs (6.0, 1.0e-3));
    CHECK_THAT (close.lineY(), WithinAbs (216.0, 1.0e-4));

    // Under the scale, it is gone and takes no mouse.
    host.set (TestProcessor::thresholdId, -70.0f);
    host.settle();
    CHECK_FALSE (close.handleCentre().has_value());
    CHECK_FALSE (close.hitTest (300, 359));
}

TEST_CASE ("The Close Line's caption shows only while the pointer is on it, and Tab reaches it after the Threshold Line")
{
    CloseHost host;
    auto& close = host.close;
    host.set (TestProcessor::depthId, 6.0f);
    host.settle();
    CHECK_FALSE (close.captionShown());
    const auto at = *close.handleCentre();
    close.mouseEnter (harness::mouseEvent (close, at, {}, at));
    CHECK (close.captionShown());
    const auto caption = close.captionBounds().getCentre();
    CHECK (close.hitTest (juce::roundToInt (caption.x), juce::roundToInt (caption.y)));
    CHECK_FALSE (close.captionBounds().contains (at));
    close.mouseExit (harness::mouseEvent (close, at, {}, at));
    CHECK_FALSE (close.captionShown());

    // Its own stop for Tab, after the Threshold Line, and a slider titled and read as its parameter.
    CHECK (close.getWantsKeyboardFocus());
    const auto order = juce::KeyboardFocusTraverser().getAllComponents (host.editor.get());
    const auto indexOf = [&order] (const juce::Component* c) { return std::find (order.begin(), order.end(), c) - order.begin(); };
    CHECK (indexOf (&host.line()) < indexOf (&close));
    CHECK (indexOf (&close) < static_cast<long> (order.size()));
    auto* handler = close.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::slider);
    CHECK (handler->getTitle() == "Depth");
    CHECK (handler->getValueInterface()->getCurrentValueAsString().endsWith ("6.0 dB"));
}

TEST_CASE ("The Close Line keeps inside the graph, shows with Threshold at the scale's end, and takes presses only near it")
{
    CloseHost host;
    auto& close = host.close;
    // Defaults, no set: Threshold -40, offset 40, the line at -80 dB, under the graph, drawn at its bottom.
    CHECK_THAT (close.lineY(), WithinAbs (359.5, 1.0e-4));
    REQUIRE (close.handleCentre().has_value());
    CHECK_THAT (close.handleCentre()->x, WithinAbs (628.0f, 1.0e-4));
    CHECK_THAT (close.handleCentre()->y, WithinAbs (359.5f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getX(), WithinAbs (453.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getY(), WithinAbs (344.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getWidth(), WithinAbs (160.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getHeight(), WithinAbs (16.0f, 1.0e-4));
    // Threshold 0, offset 0, settled: the line at the graph's top, its caption just under it.
    host.set (TestProcessor::thresholdId, 0.0f);
    host.set (TestProcessor::depthId, 0.0f);
    host.settle();
    CHECK_THAT (close.lineY(), WithinAbs (0.5, 1.0e-4));
    CHECK_THAT (close.captionBounds().getY(), WithinAbs (4.5f, 1.0e-4));
    // Threshold -60, offset 0: still shown, at the graph's bottom; -60.5: under the scale, gone.
    host.set (TestProcessor::thresholdId, -60.0f);
    host.settle();
    REQUIRE (close.handleCentre().has_value());
    CHECK_THAT (close.lineY(), WithinAbs (359.5, 1.0e-4));
    host.set (TestProcessor::thresholdId, -60.5f);
    host.settle();
    CHECK_FALSE (close.handleCentre().has_value());
    CHECK_FALSE (close.hitTest (628, 359));
    // Threshold -40, offset 6: the line at 276, its caption at 280; presses only near it.
    host.set (TestProcessor::thresholdId, -40.0f);
    host.set (TestProcessor::depthId, 6.0f);
    host.settle();
    CHECK_THAT (close.captionBounds().getX(), WithinAbs (453.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getY(), WithinAbs (280.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getWidth(), WithinAbs (160.0f, 1.0e-4));
    CHECK_THAT (close.captionBounds().getHeight(), WithinAbs (16.0f, 1.0e-4));
    CHECK (close.hitTest (300, 281));
    CHECK_FALSE (close.hitTest (300, 282));
    CHECK (close.hitTest (628, 287));
    CHECK_FALSE (close.hitTest (628, 288));
}

TEST_CASE ("A Close Line drag with Shift goes a quarter as far; a disabled line and a right press move nothing; the caption hides while dragged")
{
    CloseHost host;
    auto& close = host.close;
    host.set (TestProcessor::depthId, 6.0f);
    host.settle();
    // A Shift drag goes a quarter as far: 24 px is a dB at a quarter rate, offset 6 -> 7.
    Host::drag (close, *close.handleCentre(), 24.0f, true);
    CHECK_THAT (host.depthDb(), WithinAbs (7.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // A disabled line takes no drag.
    close.setEnabled (false);
    Host::drag (close, *close.handleCentre(), 30.0f);
    CHECK_THAT (host.depthDb(), WithinAbs (7.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    close.setEnabled (true);
    // A right-button press takes no drag either.
    const auto at = *close.handleCentre();
    close.mouseDown (harness::mouseEvent (close, at, juce::ModifierKeys::rightButtonModifier, at));
    close.mouseDrag (harness::mouseEvent (close, at.translated (0.0f, 30.0f), juce::ModifierKeys::rightButtonModifier, at));
    close.mouseUp (harness::mouseEvent (close, at.translated (0.0f, 30.0f), {}, at));
    CHECK_THAT (host.depthDb(), WithinAbs (7.0, 1.0e-3));
    CHECK (host.undoSteps() == 1);
    // The caption shows on hover and hides during the drag.
    close.mouseEnter (harness::mouseEvent (close, at, {}, at));
    CHECK (close.captionShown());
    close.mouseDown (harness::mouseEvent (close, at, juce::ModifierKeys::leftButtonModifier, at));
    CHECK_FALSE (close.captionShown());
    close.mouseUp (harness::mouseEvent (close, at, {}, at));
    CHECK (close.captionShown());
}

TEST_CASE ("Threshold Line snapshots: the lines over the graph, and the pill moved clear of a covered area", "[.screens]")
{
    Host host;
    host.processor.play ({ .inputDb = -22.0, .outputDb = -22.0, .gainReductionDb = 0.0 }, 2000);
    host.processor.play ({ .inputDb = -55.0, .outputDb = -95.0, .gainReductionDb = 40.0 }, 2000);
    host.settle (200);
    host.set (TestProcessor::thresholdId, -36.0f);
    host.set (TestProcessor::depthId, 18.0f);
    host.settle();
    harness::writeSnapshot (*host.editor, "threshold-line", {}, 1.0f);
    host.set (TestProcessor::thresholdId, -12.0f);
    host.settle();
    harness::writeSnapshot (*host.editor, "threshold-line-pill-clear", {}, 1.0f);
}

TEST_CASE ("Close Line snapshots: at rest and hovered under the Threshold Line", "[.screens]")
{
    CloseHost host;
    host.processor.play ({ .inputDb = -22.0, .outputDb = -22.0, .gainReductionDb = 0.0 }, 2000);
    host.processor.play ({ .inputDb = -55.0, .outputDb = -95.0, .gainReductionDb = 40.0 }, 2000);
    host.settle (200);
    host.set (TestProcessor::thresholdId, -36.0f);
    host.set (TestProcessor::depthId, 8.0f);
    host.settle();
    harness::writeSnapshot (*host.editor, "close-line", {}, 1.0f);
    const auto at = *host.close.handleCentre();
    host.close.mouseEnter (harness::mouseEvent (host.close, at, {}, at));
    host.settle();
    harness::writeSnapshot (*host.editor, "close-line-hovered", {}, 1.0f);
}
