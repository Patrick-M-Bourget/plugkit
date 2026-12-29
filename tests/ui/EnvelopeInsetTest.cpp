// New in plugkit, with the Envelope Inset lifted from gate1's Timing inset (gate1 at e443ce5): three parts over plugkit's
// test processor's Depth (a rise), Mix (a hold) and Threshold (a fall, as a trim: its time is the Threshold plus 100),
// each placed linearly along its part by the caller's mapping.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/GateControls.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/EnvelopeInset.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using staple::EnvelopeInset;

namespace
{

class InsetProcessor final : public TestProcessor
{
public:
    juce::RangedAudioParameter& parameterOf (const char* id) { return *parameterState().getParameter (id); }
    juce::AudioProcessorEditor* createEditor() override;
};

std::vector<EnvelopeInset::Part> partsOf (InsetProcessor& p)
{
    using Part = EnvelopeInset::Part;
    Part rise { "Rise", &p.parameterOf (TestProcessor::depthId), Part::Kind::rise,
                [] (double t) { return static_cast<float> (t / 80.0); }, [] (float x) { return 80.0 * x; } };
    Part hold { "Hold", &p.parameterOf (TestProcessor::mixId), Part::Kind::hold,
                [] (double t) { return static_cast<float> (t / 100.0); }, [] (float x) { return 100.0 * x; } };
    // A trim: the time in use is the Threshold plus 100 (20 to 100), and a dragged time sets the Threshold to it less 100.
    auto& threshold = p.parameterOf (TestProcessor::thresholdId);
    Part fall { "Fall", &threshold, Part::Kind::fall,
                [] (double t) { return static_cast<float> ((t - 20.0) / 80.0); }, [] (float x) { return 20.0 + 80.0 * x; } };
    fall.timeNow = [&threshold] { return threshold.convertFrom0to1 (threshold.getValue()) + 100.0; };
    fall.valueFor = [] (double t) { return t - 100.0; };
    fall.text = [] (double t) { return juce::String (t, 1) + " u"; };
    return { rise, hold, fall };
}

class InsetEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit InsetEditor (InsetProcessor& p) : AudioProcessorEditor (p), tick (p), inset (partsOf (p))
    {
        addAndMakeVisible (inset);
        setSize (500, 300);
    }
    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override { inset.setBounds (20, 20, inset.idealWidth(), EnvelopeInset::height); }

    plugkit::ui::EditorTick tick;
    EnvelopeInset inset;
};

juce::AudioProcessorEditor* InsetProcessor::createEditor() { return new InsetEditor (*this); }

struct Host : harness::OpenEditor<InsetProcessor>
{
    EnvelopeInset& inset() { return dynamic_cast<InsetEditor&> (*editor).inset; }
    int undoSteps() { return processor.editHistory().undoSteps(); }

    // A press at from, a drag by dx (with Shift if fine) and a release, as one gesture.
    static void drag (juce::Component& c, juce::Point<float> from, float dx, bool fine = false)
    {
        const auto to = from.translated (dx, 0.0f);
        const auto held = fine ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)
                               : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        c.mouseDown (harness::mouseEvent (c, from, held, from));
        c.mouseDrag (harness::mouseEvent (c, to, held, from));
        c.mouseUp (harness::mouseEvent (c, to, {}, from));
    }
};

} // namespace

TEST_CASE ("Gate timing parts share handle travel and preserve fast attack precision")
{
    namespace gate = plugkit::ui::gate;
    Host host;
    auto& p = host.processor;
    const auto parts = gate::timingParts (p.parameterOf (TestProcessor::depthId), p.parameterOf (TestProcessor::mixId),
                                          p.parameterOf (TestProcessor::thresholdId), gate::timingTravel (0.01, 100.0, 500.0, 5.0, 2000.0));
    REQUIRE (parts.size() == 3);
    CHECK (parts[0].text (0.01) == "0.01 ms");
    CHECK_THAT (parts[0].timeAt (-0.1f), WithinAbs (0.01, 1.0e-6));
    CHECK_THAT (parts[1].timeAt (0.5f), WithinAbs (50.0, 1.0e-4));
    CHECK_THAT (parts[2].timeAt (1.1f), WithinAbs (2000.0, 1.0e-4));
    for (const auto& part : parts)
        CHECK_THAT (part.positionOf (part.timeAt (0.37f)), WithinAbs (0.37, 1.0e-5));
}

TEST_CASE ("The Envelope Inset places each part's handle along its part by the caller's mapping, at the top after a rise or hold and the bottom after a fall")
{
    Host host;
    auto& inset = host.inset();
    REQUIRE (inset.numParts() == 3);
    CHECK (inset.getWidth() == 2 * 12 + 3 * EnvelopeInset::partWidth);
    const auto plot = inset.plotArea();
    const float part = plot.getWidth() / 3.0f;
    // Depth 40 of 80, Mix 100 of 100, Threshold -40 (time 60, halfway from 20 to 100).
    CHECK_THAT (inset.handleCentre (0).x, WithinAbs (plot.getX() + 0.5f * part, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).x, WithinAbs (plot.getX() + 2.0f * part, 1.0e-3));
    CHECK_THAT (inset.handleCentre (2).x, WithinAbs (plot.getX() + 2.5f * part, 1.0e-3));
    CHECK (juce::exactlyEqual (inset.handleCentre (0).y, plot.getY()));
    CHECK (juce::exactlyEqual (inset.handleCentre (1).y, plot.getY()));
    CHECK (juce::exactlyEqual (inset.handleCentre (2).y, plot.getBottom()));
    CHECK_THAT (inset.shownTime (2), WithinAbs (60.0, 1.0e-4));
    // At a part's start, a handle stays a little in, so two never meet.
    host.set (TestProcessor::depthId, 0.0f);
    host.settleUntil ([&] { return juce::exactlyEqual (inset.shownTime (0), 0.0); });
    CHECK (inset.handleCentre (0).x > plot.getX());
}

TEST_CASE ("Dragging an Envelope Inset handle sets only its parameter, as one undo step, a quarter as far with Shift")
{
    Host host;
    auto& inset = host.inset();
    const float part = inset.plotArea().getWidth() / 3.0f;
    const float mix = host.value (TestProcessor::mixId), threshold = host.value (TestProcessor::thresholdId);
    const int steps = host.undoSteps();
    const auto popup = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
    const auto point = inset.handleCentre (0);
    inset.mouseDown (harness::mouseEvent (inset, point, popup, point));
    inset.mouseDrag (harness::mouseEvent (inset, point.translated (part / 4, 0), popup, point));
    inset.mouseUp (harness::mouseEvent (inset, point, {}, point));
    CHECK (host.undoSteps() == steps);
    // A quarter of the part to the right: Depth 40 -> 60.
    Host::drag (inset, inset.handleCentre (0), part / 4.0f);
    CHECK_THAT (host.value (TestProcessor::depthId), WithinAbs (60.0, 0.5));
    CHECK (juce::exactlyEqual (host.value (TestProcessor::mixId), mix));
    CHECK (juce::exactlyEqual (host.value (TestProcessor::thresholdId), threshold));
    CHECK (host.undoSteps() == steps + 1);
    host.processor.editHistory().undo();
    CHECK_THAT (host.value (TestProcessor::depthId), WithinAbs (40.0, 0.5));
    // With Shift, a quarter as far: Depth 40 -> 45.
    host.settleUntil ([&] { return std::abs (inset.shownTime (0) - 40.0) < 0.5; });
    Host::drag (inset, inset.handleCentre (0), part / 4.0f, true);
    CHECK_THAT (host.value (TestProcessor::depthId), WithinAbs (45.0, 0.5));
    // Past its part's end it stops there.
    Host::drag (inset, inset.handleCentre (0), 400.0f);
    CHECK_THAT (host.value (TestProcessor::depthId), WithinAbs (80.0, 1.0e-3));
}

TEST_CASE ("An Envelope Inset part given as a trim sets its parameter through the caller's valueFor and reads its time from timeNow")
{
    Host host;
    auto& inset = host.inset();
    const float part = inset.plotArea().getWidth() / 3.0f;
    // Time 60 -> 80, a quarter of the part: the Threshold goes to 80 - 100.
    Host::drag (inset, inset.handleCentre (2), part / 4.0f);
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-20.0, 0.5));
    CHECK_THAT (inset.shownTime (2), WithinAbs (80.0, 0.5));
}

TEST_CASE ("A double-click on an Envelope Inset handle returns its parameter's default; only the handles take the mouse")
{
    Host host;
    auto& inset = host.inset();
    host.set (TestProcessor::depthId, 70.0f);
    host.settleUntil ([&] { return std::abs (inset.shownTime (0) - 70.0) < 0.5; });
    const auto at = inset.handleCentre (0);
    inset.mouseDoubleClick (harness::mouseEvent (inset, at, {}, at, 2));
    CHECK_THAT (host.value (TestProcessor::depthId), WithinAbs (40.0, 1.0e-3));

    const auto handle = inset.handleCentre (1).toInt();
    CHECK (inset.hitTest (handle.x, handle.y));
    const auto away = inset.plotArea().getCentre().translated (0.0f, 20.0f).toInt();
    CHECK_FALSE (inset.hitTest (away.x, away.y));
    CHECK_FALSE (inset.hitTest (2, 2));
}

TEST_CASE ("The Envelope Inset follows its parameters on the editor's tick, and names each part, its time shown while hovered")
{
    Host host;
    auto& inset = host.inset();
    host.set (TestProcessor::thresholdId, -70.0f);
    REQUIRE (host.settleUntil ([&] { return std::abs (inset.shownTime (2) - 30.0) < 0.01; }));
    CHECK_THAT (inset.handleCentre (2).x, WithinAbs (inset.plotArea().getX() + (2.0f + 10.0f / 80.0f) * inset.plotArea().getWidth() / 3.0f, 1.0e-3));
    const auto at = inset.handleCentre (2);
    inset.mouseMove (harness::mouseEvent (inset, at, {}, at));
    CHECK (inset.hoveredPart() == size_t { 2 });
    inset.mouseExit (harness::mouseEvent (inset, at, {}, at));
    CHECK_FALSE (inset.hoveredPart().has_value());
    CHECK (EnvelopeInset::millisecondsText (4.5) == "4.5 ms");
    CHECK (EnvelopeInset::millisecondsText (10.2721) == "10.3 ms");
    CHECK (EnvelopeInset::millisecondsText (125.62) == "126 ms");
    CHECK (EnvelopeInset::millisecondsText (120.0) == "120 ms");
    CHECK (EnvelopeInset::millisecondsText (1200.0) == "1.20 s");
    harness::writeSnapshot (inset, "envelope-inset");
}

TEST_CASE ("The Envelope Inset's plot and handles sit exactly, a little in at a part's start, taking presses within 10 px")
{
    Host host;
    auto& inset = host.inset();
    // The fixture: 312 x 118, reduced by the 12 px padding, trimmed 4 px at the top and 30 px at the bottom.
    CHECK (inset.plotArea() == juce::Rectangle<float> (12.0f, 16.0f, 288.0f, 60.0f));
    // Defaults: Depth 40 (rise, 0.5), Mix 100 (hold, 1.0), Threshold -40 (fall, time 60, 0.5).
    CHECK_THAT (inset.handleCentre (0).x, WithinAbs (60.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (0).y, WithinAbs (16.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).x, WithinAbs (204.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).y, WithinAbs (16.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (2).x, WithinAbs (252.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (2).y, WithinAbs (76.0f, 1.0e-3));
    // A press within 10 px of a handle takes it; 11 px away it is plain.
    CHECK (inset.hitTest (204, 26));
    CHECK_FALSE (inset.hitTest (204, 27));
    CHECK (inset.hitTest (70, 16));
    CHECK_FALSE (inset.hitTest (71, 16));
    // At a part's start a handle stays a little in: 0.04 of a part for a rise or fall, 0.02 for a hold.
    host.set (TestProcessor::depthId, 0.0f);
    host.set (TestProcessor::mixId, 0.0f);
    host.set (TestProcessor::thresholdId, -80.0f);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (inset.shownTime (0), 0.0) && juce::exactlyEqual (inset.shownTime (1), 0.0) && juce::exactlyEqual (inset.shownTime (2), 20.0); }));
    CHECK_THAT (inset.handleCentre (0).x, WithinAbs (15.84f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).x, WithinAbs (109.92f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (2).x, WithinAbs (207.84f, 1.0e-3));
}

TEST_CASE ("The Envelope Inset takes the nearest handle, holds its times while one is dragged, and shows a trim's default at once")
{
    Host host;
    auto& inset = host.inset();
    host.set (TestProcessor::depthId, 80.0f);
    host.set (TestProcessor::mixId, 0.0f);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (inset.shownTime (0), 80.0) && juce::exactlyEqual (inset.shownTime (1), 0.0); }));
    // Depth 80 (rise at 1.0) and Mix 0 (hold at 0.0, least 0.02): the handles sit close together.
    CHECK_THAT (inset.handleCentre (0).x, WithinAbs (108.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (0).y, WithinAbs (16.0f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).x, WithinAbs (109.92f, 1.0e-3));
    CHECK_THAT (inset.handleCentre (1).y, WithinAbs (16.0f, 1.0e-3));
    // The nearest handle wins, either side of the middle.
    inset.mouseMove (harness::mouseEvent (inset, { 107.0f, 16.0f }, {}, juce::Point<float> (107.0f, 16.0f)));
    CHECK (inset.hoveredPart() == size_t { 0 });
    inset.mouseMove (harness::mouseEvent (inset, { 110.0f, 16.0f }, {}, juce::Point<float> (110.0f, 16.0f)));
    CHECK (inset.hoveredPart() == size_t { 1 });

    Host fresh;
    auto& freshInset = fresh.inset();
    const auto at = freshInset.handleCentre (0);
    freshInset.mouseDown (harness::mouseEvent (freshInset, at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), at));
    fresh.set (TestProcessor::mixId, 50.0f);
    fresh.settle (200);
    // While a handle is dragged, no tick re-reads the times: Mix stays as it is drawn.
    CHECK (juce::exactlyEqual (freshInset.shownTime (1), 100.0));
    freshInset.mouseUp (harness::mouseEvent (freshInset, at, {}, at));
    // The mouseUp catches up at once, without a settle.
    CHECK_THAT (freshInset.shownTime (1), WithinAbs (50.0, 1.0e-4));

    // A trim's default at a double-click, at once.
    fresh.set (TestProcessor::thresholdId, -70.0f);
    REQUIRE (fresh.settleUntil ([&] { return std::abs (freshInset.shownTime (2) - 30.0) < 0.01; }));
    CHECK_THAT (freshInset.handleCentre (2).x, WithinAbs (216.0f, 1.0e-3));
    const auto steps = fresh.undoSteps();
    const auto away = freshInset.plotArea().getCentre().translated (0.0f, 20.0f);
    freshInset.mouseDoubleClick (harness::mouseEvent (freshInset, away, {}, away, 2));
    CHECK_THAT (fresh.value (TestProcessor::thresholdId), WithinAbs (-70.0, 1.0e-3));
    CHECK (fresh.undoSteps() == steps);
    const auto handle = freshInset.handleCentre (2);
    freshInset.mouseDoubleClick (harness::mouseEvent (freshInset, handle, {}, handle, 2));
    CHECK_THAT (fresh.value (TestProcessor::thresholdId), WithinAbs (-40.0, 1.0e-3));
    CHECK_THAT (freshInset.shownTime (2), WithinAbs (60.0, 1.0e-4));
    CHECK (fresh.undoSteps() == steps + 1);

    CHECK (EnvelopeInset::millisecondsText (9.94) == "9.9 ms");
    CHECK (EnvelopeInset::millisecondsText (10.0) == "10 ms");
    CHECK (EnvelopeInset::millisecondsText (999.0) == "999 ms");
    CHECK (EnvelopeInset::millisecondsText (1000.0) == "1.00 s");
}

TEST_CASE ("The optional envelope rise is painted without changing the handle position")
{
    Host host;
    host.settle();
    auto& inset = host.inset();
    const auto centre = inset.handleCentre (0);
    int calls = 0;
    inset.riseAt = [&calls] (float t) { ++calls; return t * t; };
    const auto image = inset.createComponentSnapshot (inset.getLocalBounds());
    inset.riseAt = {};
    CHECK (image.isValid());
    CHECK (calls > 0);
    CHECK (inset.handleCentre (0) == centre);
}
