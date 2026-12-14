// New in plugkit, with the Envelope Inset lifted from gate1's Timing inset (gate1 at e443ce5): three parts over plugkit's
// test processor's Depth (a rise), Mix (a hold) and Threshold (a fall, as a trim: its time is the Threshold plus 100),
// each placed linearly along its part by the caller's mapping.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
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
    CHECK (EnvelopeInset::millisecondsText (120.0) == "120 ms");
    CHECK (EnvelopeInset::millisecondsText (1200.0) == "1.20 s");
    harness::writeSnapshot (inset, "envelope-inset");
}
