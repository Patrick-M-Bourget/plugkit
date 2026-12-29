// New in plugkit with the controls lifted from FabFilter Timeless 3's ideas (plugkit#368 to plugkit#374): the Arc Slider, a
// knob's power toggle and end labels, the side buttons at a knob's base, the Tap Label and the Split Readout, against
// plugkit's test editor (TestProcessor.h): Mix stands in for a Width, Phase Invert for an effect's power and its two
// sides, Gain and Mix for a Time's left and right.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/controls/ArcSlider.h"
#include "plugkit/ui/staple/controls/KnobSideButtons.h"
#include "plugkit/ui/staple/controls/KnobTooltip.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/ParseValue.h"
#include "plugkit/ui/staple/controls/PowerToggle.h"
#include "plugkit/ui/staple/controls/SplitReadout.h"
#include "plugkit/ui/staple/controls/TapLabel.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;

namespace
{
namespace colour = staple::tokens::colour;

struct Gestures final : juce::AudioProcessorListener
{
    int begun = 0, open = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override
    {
        ++begun;
        ++open;
    }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { --open; }
};

const auto held = juce::ModifierKeys().withFlags (juce::ModifierKeys::leftButtonModifier);

void click (juce::Component& c, juce::Point<float> at, int clicks = 1)
{
    c.mouseDown (harness::mouseEvent (c, at, held, at, clicks));
    c.mouseUp (harness::mouseEvent (c, at, {}, at, clicks));
}

void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> delta)
{
    c.mouseDown (harness::mouseEvent (c, from, held, from, 1));
    c.mouseDrag (harness::mouseEvent (c, from + delta, held, from, 1));
    c.mouseUp (harness::mouseEvent (c, from + delta, {}, from, 1));
}

juce::Image render (juce::Component& c)
{
    return harness::paintImage (c.getWidth(), c.getHeight(), [&c] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        c.paintEntireComponent (g, true);
    });
}

// Whether a pixel is curveMain's amber: red well over blue.
bool amber (juce::Colour pixel) { return pixel.getRed() > 150 && pixel.getRed() > pixel.getBlue() + 80; }

// Whether any pixel in area is amber.
bool anyAmber (const juce::Image& image, juce::Rectangle<int> area)
{
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (amber (image.getPixelAt (x, y)))
                return true;
    return false;
}

// A Width: an Arc Slider on Mix up a 50 px knob's left side, MONO to STEREO.
struct ArcEditor : harness::OpenEditor<TestProcessor>
{
    std::unique_ptr<staple::ArcSlider> arc;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;

    ArcEditor()
    {
        arc = std::make_unique<staple::ArcSlider> (36.0f, 215.0f, 325.0f, "Width");
        arc->setEndMarks ({ "Mono" }, { "Stereo" });
        attachment = std::make_unique<juce::SliderParameterAttachment> (parameter (TestProcessor::mixId), *arc);
        editor->addAndMakeVisible (*arc);
        arc->setBounds (60, 200, arc->idealSize(), arc->idealSize());
        settle();
    }
    ~ArcEditor()
    {
        attachment.reset();
        editor->removeChildComponent (arc.get());
    }
    // The point on the arc at proportion of its span.
    juce::Point<float> onArc (float proportion) const
    {
        const float angle = juce::degreesToRadians (arc->fromDegrees() + (arc->toDegrees() - arc->fromDegrees()) * proportion);
        return arc->getFaceCentre().getPointOnCircumference (arc->getRadius(), angle);
    }
};

} // namespace

TEST_CASE ("An Arc Slider takes presses only on its band, drags its value up its arc, and resets on a double-click")
{
    ArcEditor host;
    auto& arc = *host.arc;
    const auto centre = arc.getFaceCentre();
    // On the band, not inside it (the knob's face), not outside it, not past its ends.
    CHECK (arc.hitTest (juce::roundToInt (host.onArc (0.5f).x), juce::roundToInt (host.onArc (0.5f).y)));
    CHECK_FALSE (arc.hitTest (juce::roundToInt (centre.x), juce::roundToInt (centre.y)));
    CHECK_FALSE (arc.hitTest (juce::roundToInt (centre.x - arc.getRadius() - 12.0f), juce::roundToInt (centre.y)));
    CHECK_FALSE (arc.hitTest (juce::roundToInt (centre.x + arc.getRadius()), juce::roundToInt (centre.y)));
    const auto pastEnd = centre.getPointOnCircumference (arc.getRadius(), juce::degreesToRadians (180.0f));
    CHECK_FALSE (arc.hitTest (juce::roundToInt (pastEnd.x), juce::roundToInt (pastEnd.y)));

    // Up raises it, as a Knob's drag: down from full, then back.
    Gestures log;
    host.processor.addListener (&log);
    drag (arc, host.onArc (0.5f), { 0.0f, 100.0f });
    CHECK (host.parameter (TestProcessor::mixId).getValue() < 0.75f);
    CHECK (log.begun == 1);
    CHECK (log.open == 0);
    CHECK_THAT (arc.valueAngle(), WithinAbs (juce::degreesToRadians (215.0f + 110.0f * host.parameter (TestProcessor::mixId).getValue()), 1.0e-3));
    // A double-click resets it to its default (100%).
    arc.mouseDown (harness::mouseEvent (arc, host.onArc (0.3f), held, host.onArc (0.3f), 2));
    arc.mouseUp (harness::mouseEvent (arc, host.onArc (0.3f), {}, host.onArc (0.3f), 2));
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (1.0, 1.0e-6));
    host.processor.removeListener (&log);

    // Its Readout names it, and reads its value.
    CHECK (arc.tooltipTitle() == "Width");
}

TEST_CASE ("An Arc Slider draws its value along its arc in amber, its end marks beyond its ends, inside its ideal size")
{
    ArcEditor host;
    auto& arc = *host.arc;
    arc.setColour (staple::LookAndFeel::accentId, colour::curveMain);
    host.set (TestProcessor::mixId, 50.0f);
    host.settle();
    const auto image = render (arc);
    const auto lit = host.onArc (0.2f).roundToInt(), unlit = host.onArc (0.85f).roundToInt();
    CHECK (anyAmber (image, juce::Rectangle<int> (5, 5).withCentre (lit)));
    CHECK_FALSE (anyAmber (image, juce::Rectangle<int> (5, 5).withCentre (unlit)));
    for (const bool low : { true, false })
    {
        const auto mark = arc.endMarkCentre (low);
        CHECK (arc.getLocalBounds().toFloat().contains (
            juce::Rectangle<float> (staple::ArcSlider::markWidth, staple::ArcSlider::markHeight).withCentre (mark)));
    }
    // MONO under STEREO: the low end below the high one, on the left.
    CHECK (arc.endMarkCentre (true).y > arc.endMarkCentre (false).y);
    CHECK (arc.endMarkCentre (true).x < arc.getFaceCentre().x);
}

TEST_CASE ("A power knob shows arrow adjustments and F2 edits the amount without toggling power")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob drive (host.parameter (TestProcessor::mixId), "Drive", 40.0f);
    host.editor->addAndMakeVisible (drive);
    auto& knob = drive.knob();
    drive.setBounds (40, 200, knob.getIdealSize(), drive.idealHeight());
    const auto attachment = staple::attachPowerToggle (knob, host.parameter (TestProcessor::invertId));
    knob.grabKeyboardFocus();
    const juce::KeyPress enter (juce::KeyPress::returnKey);
    REQUIRE (host.press (enter));
    CHECK (knob.isPowerOn());
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::downKey)));
    REQUIRE (knob.isTooltipShown());
    CHECK (knob.getKnobTooltip()->valueText() == knob.tooltipValue());
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::F2Key)));
    REQUIRE (knob.getKnobTooltip()->isEditing());
    knob.getKnobTooltip()->getEditor()->setText ("23");
    REQUIRE (host.press (enter));
    CHECK_THAT (knob.getValue(), WithinAbs (23, 0.001));
    CHECK (knob.hasKeyboardFocus (false));
    CHECK (knob.isPowerOn());
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK_FALSE (knob.isPowerOn());
}

TEST_CASE ("A knob's power toggle turns on and off on a click, not on a drag, and a double-click leaves it as it was")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob drive (host.parameter (TestProcessor::mixId), "Drive", 40.0f);
    host.editor->addAndMakeVisible (drive);
    drive.setBounds (40, 200, drive.knob().getIdealSize(), drive.idealHeight());
    auto& knob = drive.knob();
    auto& power = host.parameter (TestProcessor::invertId);
    const auto attachment = staple::attachPowerToggle (knob, power);
    CHECK (knob.hasPowerToggle());
    CHECK_FALSE (knob.isPowerOn());

    Gestures log;
    host.processor.addListener (&log);
    const auto centre = knob.getFaceCentre();
    click (knob, centre);
    CHECK (power.getValue() > 0.5f);
    CHECK (knob.isPowerOn());
    CHECK (log.begun == 1);
    CHECK (log.open == 0);

    // A drag sets the amount and leaves the power alone.
    const float mix = host.parameter (TestProcessor::mixId).getValue();
    drag (knob, centre, { 0.0f, 60.0f });
    CHECK (power.getValue() > 0.5f);
    CHECK (host.parameter (TestProcessor::mixId).getValue() < mix);
    // A small wobble is still a click.
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre, 1));
    knob.mouseDrag (harness::mouseEvent (knob, centre.translated (1.0f, 1.0f), held, centre, 1));
    knob.mouseUp (harness::mouseEvent (knob, centre.translated (1.0f, 1.0f), {}, centre, 1));
    CHECK (power.getValue() < 0.5f);

    const float heldValue = host.parameter (TestProcessor::mixId).getValue();
    drag (knob, centre, { 0.0f, -60.0f });
    CHECK (host.parameter (TestProcessor::mixId).getValue() == heldValue);
    CHECK_FALSE (knob.isPowerOn());
    CHECK_FALSE (knob.keyPressed (juce::KeyPress (juce::KeyPress::F2Key)));
    click (knob, centre, 1);
    click (knob, centre, 2);
    CHECK (knob.isPowerOn());
    CHECK (host.parameter (TestProcessor::mixId).getValue() == heldValue);
    const auto rim = centre.translated (knob.getFaceRadius() - 2.0f, 0.0f);
    click (knob, rim, 1);
    click (knob, rim, 2);
    CHECK (knob.isPowerOn());
    click (knob, centre);
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (1.0, 1.0e-6));
    CHECK (log.open == 0);

    // Space toggles it; the host's change shows.
    CHECK (knob.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (power.getValue() > 0.5f);
    host.set (TestProcessor::invertId, 0.0f);
    host.settle();
    CHECK_FALSE (knob.isPowerOn());
    host.processor.removeListener (&log);
}

TEST_CASE ("First edit can power a knob and sibling ring in one undo step without waking on automation or reset")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob drive (host.parameter (TestProcessor::mixId), "Drive", 64.0f);
    host.editor->addAndMakeVisible (drive);
    auto& knob = drive.knob();
    drive.setBounds (40, 200, knob.getIdealSize(), drive.idealHeight());
    staple::useUnitEntry (knob, "%");
    staple::ParameterRing ring (knob, host.parameter (TestProcessor::gainId));
    auto attachment = staple::attachPowerToggle (knob, host.parameter (TestProcessor::invertId));
    attachment->activateOnEdit (knob);
    attachment->activateOnEdit (ring);
    auto& history = host.processor.editHistory();
    const int initial = history.undoSteps();
    REQUIRE_FALSE (knob.isPowerOn());
    CHECK_FALSE (knob.commitTypedText ("oops"));
    REQUIRE (knob.commitTypedText ("100%"));
    drag (knob, knob.getFaceCentre(), { 0.0f, -30.0f });
    CHECK_FALSE (knob.isPowerOn());
    CHECK (history.undoSteps() == initial);
    drag (knob, knob.getFaceCentre(), { 0.0f, 30.0f });
    REQUIRE (knob.isPowerOn());
    REQUIRE (knob.getValue() < 100.0);
    REQUIRE (history.undoSteps() == initial + 1);
    history.undo();
    CHECK_FALSE (knob.isPowerOn());
    CHECK_THAT (knob.getValue(), WithinAbs (100, 0.001));
    host.set (TestProcessor::mixId, 0.5f);
    host.settle();
    CHECK_FALSE (knob.isPowerOn());
    REQUIRE (knob.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)));
    CHECK_FALSE (knob.isPowerOn());
    CHECK_THAT (knob.getValue(), WithinAbs (100, 0.001));
    const int beforeRing = history.undoSteps();
    REQUIRE (ring.commitTypedText ("6"));
    CHECK (knob.isPowerOn());
    REQUIRE (history.undoSteps() == beforeRing + 1);
    history.undo();
    CHECK_FALSE (knob.isPowerOn());
    CHECK_THAT (ring.getValue(), WithinAbs (0, 0.001));
    attachment.reset();
    CHECK_FALSE (ring.activateOnChange);
    CHECK_FALSE (knob.activateOnChange);
}

TEST_CASE ("Wheel power lives above the numeric readout and leaves drag, reset and text entry on the amount")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Wheel wheel (host.parameter (TestProcessor::mixId), "Amount", staple::tokens::knob::refined::large);
    wheel.setLook (staple::Knob::Look::refined);
    host.editor->addAndMakeVisible (wheel);
    wheel.setBounds (40, 200, wheel.idealWidth(), wheel.idealHeight());
    auto& knob = wheel.knob();
    auto& stage = host.parameter (TestProcessor::invertId);
    CHECK (wheel.powerBounds().isEmpty());
    auto power = staple::attachPowerToggle (knob, stage);
    const auto target = wheel.powerBounds();
    REQUIRE_FALSE (target.isEmpty());
    REQUIRE (target.getBottom() < wheel.faceCentre().y);
    const auto glyph = knob.getLocalPoint (&wheel, target.getCentre());
    const auto centre = knob.getFaceCentre();
    const auto spoken = [&] { return knob.spokenValue (knob.getValue()); };
    CHECK (spoken().contains (stage.getName (64)));
    CHECK (spoken().endsWith (" off"));
    click (knob, centre);
    CHECK_FALSE (knob.isPowerOn());
    click (knob, glyph);
    REQUIRE (knob.isPowerOn());
    CHECK (spoken().endsWith (" on"));
    const double initial = knob.getValue();
    drag (knob, glyph, { 0.0f, 40.0f });
    CHECK (knob.getValue() < initial);
    CHECK (knob.isPowerOn());
    click (knob, centre, 2);
    CHECK_THAT (knob.getValue(), WithinAbs (initial, 0.001));
    knob.grabKeyboardFocus();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::F2Key)));
    REQUIRE (knob.getKnobTooltip()->isEditing());
    knob.getKnobTooltip()->getEditor()->setText ("37");
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK_THAT (knob.getValue(), WithinAbs (37, 0.001));
    const auto saved = wheel.valueText();
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::spaceKey)));
    REQUIRE_FALSE (knob.isPowerOn());
    drag (knob, centre, { 0.0f, 40.0f });
    CHECK (wheel.valueText() == saved);
    REQUIRE (host.press (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (knob.isPowerOn());
    power.reset();
    CHECK (wheel.powerBounds().isEmpty());
    CHECK (spoken() == saved);
}

TEST_CASE ("Only primary clicks toggle face power and a host change cancels a pending click or drag")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Wheel wheel (host.parameter (TestProcessor::mixId), "Amount", staple::tokens::knob::refined::large);
    host.editor->addAndMakeVisible (wheel);
    wheel.setBounds (40, 200, wheel.idealWidth(), wheel.idealHeight());
    auto& knob = wheel.knob();
    auto power = staple::attachPowerToggle (knob, host.parameter (TestProcessor::invertId));
    const auto glyph = knob.getLocalPoint (&wheel, wheel.powerBounds().getCentre());
    const auto centre = knob.getFaceCentre();
    const auto down = [&] { knob.mouseDown (harness::mouseEvent (knob, glyph, held, glyph)); };
    const auto up = [&] { knob.mouseUp (harness::mouseEvent (knob, glyph, {}, glyph)); };
    const auto checkIgnored = [&] (juce::ModifierKeys mods) {
        knob.mouseDown (harness::mouseEvent (knob, glyph, mods, glyph));
        up();
        CHECK_FALSE (knob.isPowerOn());
    };
    checkIgnored (juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));
    checkIgnored (held.withFlags (juce::ModifierKeys::rightButtonModifier));
   #if JUCE_MAC
    checkIgnored (held.withFlags (juce::ModifierKeys::ctrlModifier));
   #endif

    // Releasing a click must not undo the host's new setting in either direction.
    for (const float next : { 1.0f, 0.0f })
    {
        down();
        host.set (TestProcessor::invertId, next);
        up();
        CHECK (knob.isPowerOn() == (next > 0.5f));
    }

    host.set (TestProcessor::invertId, 1.0f);
    host.set (TestProcessor::mixId, 50.0f);
    host.settle();
    const auto start = knob.getValue();
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre));
    knob.mouseDrag (harness::mouseEvent (knob, glyph, held, centre));
    const auto atPower = knob.getValue();
    CHECK (atPower > start);
    CHECK (knob.isPowerOn());
    host.set (TestProcessor::invertId, 0.0f);
    host.set (TestProcessor::invertId, 1.0f);
    knob.mouseDrag (harness::mouseEvent (knob, centre, held, centre));
    knob.mouseUp (harness::mouseEvent (knob, centre, {}, centre));
    CHECK_THAT (knob.getValue(), WithinAbs (atPower, 0.001));
    CHECK (knob.isPowerOn());
}

TEST_CASE ("The first drag from a power glyph stays live after activation and commits one edit")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob drive (host.parameter (TestProcessor::mixId), "Drive", 64.0f);
    host.editor->addAndMakeVisible (drive);
    auto& knob = drive.knob();
    drive.setBounds (40, 200, knob.getIdealSize(), drive.idealHeight());
    auto power = staple::attachPowerToggle (knob, host.parameter (TestProcessor::invertId));
    power->activateOnEdit (knob);
    auto& history = host.processor.editHistory();
    const auto before = history.undoSteps();
    const auto centre = knob.getFaceCentre();
    const auto end = centre.translated (0.0f, 60.0f);
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre));
    knob.mouseDrag (harness::mouseEvent (knob, centre.translated (0.0f, 20.0f), held, centre));
    const auto first = knob.getValue();
    REQUIRE (knob.isPowerOn());
    knob.mouseDrag (harness::mouseEvent (knob, end, held, centre));
    knob.mouseUp (harness::mouseEvent (knob, end, {}, centre));
    CHECK (knob.getValue() < first);
    REQUIRE (history.undoSteps() == before + 1);
    history.undo();
    CHECK_FALSE (knob.isPowerOn());
    CHECK_THAT (knob.getValue(), WithinAbs (100, 0.001));
}

TEST_CASE ("A knob's power glyph is amber while on and grey while off, and its arc dims while off")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob knob (40.0f, "Drive");
    knob.setArcColour (colour::curveMain);
    knob.setBounds (0, 0, knob.getIdealSize(), knob.getIdealSize());
    bool on = true;
    knob.setPowerToggle ([&on] { return on; }, [&on] (bool now) { on = now; });
    const auto centre = knob.getFaceCentre().roundToInt();
    const auto glyph = juce::Rectangle<int> (10, 10).withCentre (centre);
    CHECK (anyAmber (render (knob), glyph));
    on = false;
    CHECK_FALSE (anyAmber (render (knob), glyph));
    knob.setPowerToggle ({}, {});
    CHECK_FALSE (knob.hasPowerToggle());
    CHECK (knob.isPowerOn());
}

TEST_CASE ("A knob's end labels sit past its sweep's ends, outside its face, inside its ideal size")
{
    staple::Knob knob (40.0f, "Pitch");
    const int before = knob.getIdealSize();
    knob.setEndLabels ({ "-12" }, { "+12" });
    CHECK (knob.getIdealSize() >= before);
    knob.setBounds (0, 0, knob.getIdealSize(), knob.getIdealSize());
    const auto centre = knob.getFaceCentre();
    for (const bool low : { true, false })
    {
        const auto at = knob.endLabelCentre (low);
        CHECK (at.y - staple::Knob::endLabelHeight / 2.0f > centre.y + knob.getFaceRadius() - 1.0f);
        CHECK ((at.x < centre.x) == low);
        CHECK (knob.getLocalBounds().toFloat().contains (
            juce::Rectangle<float> (staple::Knob::endLabelWidth, staple::Knob::endLabelHeight).withCentre (at)));
    }
    // An icon at an end draws too.
    knob.setEndLabels (staple::Icon::lowCut, staple::Icon::highCut);
    const auto image = render (knob);
    bool drawn = false;
    const auto area = juce::Rectangle<float> (10.0f, 10.0f).withCentre (knob.endLabelCentre (true)).toNearestInt();
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            drawn = drawn || image.getPixelAt (x, y).getBrightness() > 0.3f;
    CHECK (drawn);
}

TEST_CASE ("Side buttons sit at a knob's base, left and right, below its centre, and set their parameters")
{
    harness::OpenEditor<TestProcessor> host;
    staple::LabelledKnob feedback (host.parameter (TestProcessor::mixId), "Feedback", 50.0f);
    host.editor->addAndMakeVisible (feedback);
    feedback.setBounds (100, 200, feedback.knob().getIdealSize(), feedback.idealHeight());
    staple::KnobSideButtons sides ("Invert Left", "Invert Right");
    feedback.addAndMakeVisible (sides.left());
    feedback.addAndMakeVisible (sides.right());
    sides.attach (host.parameter (TestProcessor::invertId), host.parameter (TestProcessor::bypassId));
    sides.place (feedback.knob());
    const auto centre = feedback.knob().getBounds().toFloat().getCentre();
    const auto l = sides.left().getBounds().toFloat().getCentre(), r = sides.right().getBounds().toFloat().getCentre();
    CHECK (l.x < centre.x - feedback.knob().getFaceRadius() * 0.8f);
    CHECK (r.x > centre.x + feedback.knob().getFaceRadius() * 0.8f);
    CHECK (l.y > centre.y);
    CHECK_THAT (l.y, WithinAbs (r.y, 0.5));
    CHECK_THAT (centre.x - l.x, WithinAbs (r.x - centre.x, 1.0));
    // Off the face.
    CHECK (l.getDistanceFrom (centre) - staple::KnobSideButtons::side / 2.0f >= feedback.knob().getFaceRadius() - 1.0f);

    sides.left().setToggleState (true, juce::sendNotificationSync);
    CHECK (host.parameter (TestProcessor::invertId).getValue() > 0.5f);
    CHECK (host.parameter (TestProcessor::bypassId).getValue() < 0.5f);
    CHECK (sides.left().isLit());
}

TEST_CASE ("A Tap Label reads TAP while hovered, lights a dot per tap and reports the average time between taps")
{
    staple::TapLabel label ("Delay");
    label.setSize (100, 24);
    std::vector<double> reported;
    label.onTapped = [&reported] (double seconds) { reported.push_back (seconds); };
    CHECK (label.shownText() == "Delay");
    label.mouseEnter (harness::mouseEvent (label, { 50.0f, 8.0f }));
    CHECK (label.shownText() == "Tap");
    CHECK (label.getTitle() == "Tap Delay");

    label.tapAt (10.0);
    CHECK (reported.empty());
    CHECK (label.litDots() == 1);
    label.tapAt (10.5);
    label.tapAt (11.1);
    REQUIRE (reported.size() == 2);
    CHECK_THAT (reported[0], WithinAbs (0.5, 1.0e-9));
    CHECK_THAT (reported[1], WithinAbs (0.55, 1.0e-9));
    CHECK (label.litDots() == 3);
    // Only the last maxIntervals intervals count.
    for (int i = 0; i < 6; ++i)
        label.tapAt (12.0 + i * 0.25);
    CHECK_THAT (reported.back(), WithinAbs (0.25, 1.0e-9));
    CHECK (label.tapsInRun() == 9);
    CHECK (label.litDots() == 1); // wrapped round eight dots
    // A pause past the timeout starts a new run.
    label.tapAt (20.0);
    CHECK (label.tapsInRun() == 1);
    const auto count = reported.size();
    label.tapAt (20.4);
    CHECK (reported.size() == count + 1);
    CHECK_THAT (reported.back(), WithinAbs (0.4, 1.0e-9));

    // Off for tapping (Sync on): the plain name, and taps do nothing.
    label.setTapEnabled (false);
    CHECK (label.shownText() == "Delay");
    label.tapAt (21.0);
    CHECK (label.tapsInRun() == 0);
    CHECK (reported.size() == count + 1);
}

TEST_CASE ("A Tap Label on a wheel's name line takes the line, and a click on it taps")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Gain");
    host.editor->addAndMakeVisible (wheel);
    staple::TapLabel label ("Gain");
    wheel.setNameComponent (&label, 24);
    wheel.setBounds (40, 200, wheel.idealWidth(), wheel.idealHeight());
    int taps = 0;
    label.onTapped = [&taps] (double) { ++taps; };
    click (label, { 50.0f, 8.0f });
    click (label, { 50.0f, 8.0f });
    CHECK (taps == 1);
    CHECK (label.getHeight() == 24);
    wheel.setNameComponent (nullptr);
}

TEST_CASE ("A Split Readout shows a value chip either side of the name, follows its parameters, and types into a side")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SplitReadout readout ("Delay");
    host.editor->addAndMakeVisible (readout);
    readout.setBounds (40, 200, 200, 18);
    CHECK (readout.chipBounds (true).isEmpty());
    readout.setSide (true, &host.parameter (TestProcessor::gainId), [] (double plain) { return juce::String (plain, 1); });
    readout.setSide (false, &host.parameter (TestProcessor::mixId));
    CHECK (readout.sideText (true) == "0.0");
    CHECK (readout.sideText (false) == host.parameter (TestProcessor::mixId).getCurrentValueAsText());
    const auto l = readout.chipBounds (true), r = readout.chipBounds (false);
    CHECK (l.getRight() < 100.0f);
    CHECK (r.getX() > 100.0f);
    CHECK_THAT (100.0f - l.getRight(), WithinAbs (r.getX() - 100.0f, 0.5));

    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    CHECK (readout.sideText (true) == "6.0");

    Gestures log;
    host.processor.addListener (&log);
    CHECK (readout.typeInto (true, "-12"));
    CHECK_THAT (host.parameter (TestProcessor::gainId).convertFrom0to1 (host.parameter (TestProcessor::gainId).getValue()), WithinAbs (-12.0, 1.0e-3));
    CHECK (log.begun == 1);
    CHECK (log.open == 0);
    CHECK_FALSE (readout.typeInto (true, "  "));
    // A side's own parsing.
    readout.setSide (false, &host.parameter (TestProcessor::mixId), {}, [] (const juce::String& t) -> std::optional<double> {
        if (t == "half")
            return 50.0;
        return std::nullopt;
    });
    CHECK (readout.typeInto (false, "half"));
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (0.5, 1.0e-4));
    CHECK_FALSE (readout.typeInto (false, "nope"));
    host.processor.removeListener (&log);

    // A double-click on a chip opens a field over it.
    readout.mouseDoubleClick (harness::mouseEvent (readout, l.getCentre(), held, l.getCentre(), 2));
    CHECK (readout.isTyping());
}

TEST_CASE ("Timeless-style controls snapshot: an arc beside a knob, power toggles, end labels, side buttons, a wheel's corners and split name", "[.screens]")
{
    harness::OpenEditor<TestProcessor> host;
    struct Board final : juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    } board;
    board.setSize (900, 330);
    host.editor->addAndMakeVisible (board);

    staple::LabelledKnob drive (host.parameter (TestProcessor::depthId), "Drive", 38.0f), pitch (host.parameter (TestProcessor::gainId), "Pitch", 38.0f);
    drive.setAccent (colour::curveMain);
    pitch.setAccent (colour::curveMain);
    drive.knob().setEndLabels ({ "0%" }, { "100" });
    pitch.knob().setEndLabels ({ "-12" }, { "+12" });
    bool driveOn = true, pitchOn = false;
    drive.knob().setPowerToggle ([&] { return driveOn; }, [&] (bool b) { driveOn = b; });
    pitch.knob().setPowerToggle ([&] { return pitchOn; }, [&] (bool b) { pitchOn = b; });
    for (auto* k : { &drive, &pitch })
        board.addAndMakeVisible (*k);
    drive.setBounds (30, 120, drive.knob().getIdealSize(), drive.idealHeight());
    pitch.setBounds (110, 120, pitch.knob().getIdealSize(), pitch.idealHeight());

    staple::Wheel wheel (host.parameter (TestProcessor::frequencyId), "Delay");
    wheel.setAccent (colour::curveMain);
    staple::IconButton freeze ("Freeze", staple::Icon::freeze), sync ("Sync", staple::Icon::sync), pingPong ("Ping-Pong", staple::Icon::next),
        mode ("Mode", staple::Icon::restart);
    wheel.setCornerIcon (staple::Wheel::Corner::upperLeft, &freeze);
    wheel.setCornerIcon (staple::Wheel::Corner::upperRight, &sync);
    wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, &pingPong);
    wheel.setCornerIcon (staple::Wheel::Corner::lowerRight, &mode);
    staple::SplitReadout split ("Delay");
    split.setSide (true, &host.parameter (TestProcessor::gainId), [] (double) { return juce::String ("379.1"); });
    split.setSide (false, &host.parameter (TestProcessor::mixId), [] (double) { return juce::String ("350.0"); });
    wheel.setNameComponent (&split, 18);
    board.addAndMakeVisible (wheel);
    wheel.setBounds (210, 20, wheel.idealWidth(), wheel.idealHeight());

    staple::LabelledKnob feedback (host.parameter (TestProcessor::thresholdId), "Feedback", 50.0f);
    feedback.setAccent (colour::curveMain);
    board.addAndMakeVisible (feedback);
    feedback.setBounds (wheel.getRight() + 20, 110, feedback.knob().getIdealSize() + 40, feedback.idealHeight());
    staple::KnobSideButtons sides ("Invert Left", "Invert Right");
    feedback.addAndMakeVisible (sides.left());
    feedback.addAndMakeVisible (sides.right());
    sides.place (feedback.knob());
    sides.right().setToggleState (true, juce::dontSendNotification);

    staple::LabelledKnob wet (host.parameter (TestProcessor::ratioId), "Wet", 50.0f);
    wet.setAccent (colour::curveMain);
    staple::ArcSlider width (40.0f, 215.0f, 325.0f, "Width");
    width.setEndMarks ({ "Mono" }, { "Stereo" });
    juce::SliderParameterAttachment widthAttachment (host.parameter (TestProcessor::mixId), width);
    board.addAndMakeVisible (wet);
    board.addAndMakeVisible (width);
    wet.setBounds (feedback.getRight() + 90, 110, wet.knob().getIdealSize(), wet.idealHeight());
    const auto wetCentre = wet.getPosition() + wet.knob().getBounds().getCentre();
    width.setBounds (juce::Rectangle<int> (width.idealSize(), width.idealSize()).withCentre (wetCentre));
    host.set (TestProcessor::mixId, 70.0f);

    staple::TapLabel tapLabel ("Delay");
    board.addAndMakeVisible (tapLabel);
    tapLabel.setBounds (wet.getRight() + 50, 150, 90, 24);
    tapLabel.mouseEnter (harness::mouseEvent (tapLabel, { 40.0f, 8.0f }));
    tapLabel.tapAt (1.0);
    tapLabel.tapAt (1.5);
    tapLabel.tapAt (2.0);
    host.settle();

    harness::writeSnapshot (board, "timeless-controls");
    host.editor->removeChildComponent (&board);
}

TEST_CASE ("An Arc Slider's band is exactly its hit width across, and its ideal size holds its glow or, on a short arc, its end marks")
{
    ArcEditor host;
    auto& arc = *host.arc;
    // On the 9 o'clock line, the band is exactly hitWidth / 2 (7 px) either side of the radius.
    CHECK (arc.isOnArc (juce::Point<float> (0.0f, 43.0f)));
    CHECK (arc.isOnArc (juce::Point<float> (14.0f, 43.0f)));
    CHECK_FALSE (arc.isOnArc (juce::Point<float> (-0.5f, 43.0f)));
    CHECK_FALSE (arc.isOnArc (juce::Point<float> (14.5f, 43.0f)));
    // The glow (36 + 7 = 43) beats the marks (|x| 6.947 + 20; |y| 35.323 + 5).
    CHECK (arc.idealSize() == 86);
    const auto low = arc.endMarkCentre (true), high = arc.endMarkCentre (false);
    CHECK_THAT (low.x, WithinAbs (36.0527f, 1.0e-3));
    CHECK_THAT (low.y, WithinAbs (78.3233f, 1.0e-3));
    CHECK_THAT (high.x, WithinAbs (36.0527f, 1.0e-3));
    CHECK_THAT (high.y, WithinAbs (7.6767f, 1.0e-3));
    // A short arc: the marks' half width (25.9515 + 20 = 45.95) beats the glow, so 92.
    staple::ArcSlider shortArc (36.0f, 70.0f, 110.0f, "Width");
    shortArc.setEndMarks ({ "Mono" }, { "Stereo" });
    CHECK (shortArc.idealSize() == 92);
}

TEST_CASE ("A knob's power toggle takes a press moved exactly its slop, and not one released past it, ended disabled, pressed right or across a new toggle")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob knob (40.0f, "Drive");
    host.editor->addAndMakeVisible (knob);
    knob.setBounds (0, 0, knob.getIdealSize(), knob.getIdealSize());
    bool on = false;
    knob.setPowerToggle ([&on] { return on; }, [&on] (bool now) { on = now; });
    const auto centre = knob.getFaceCentre();

    // A press moved exactly its slop is a click.
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre, 1));
    knob.mouseDrag (harness::mouseEvent (knob, centre.translated (3.0f, 0.0f), held, centre, 1));
    knob.mouseUp (harness::mouseEvent (knob, centre.translated (3.0f, 0.0f), {}, centre, 1));
    CHECK (on);

    // A release past the slop, with no drag between, is not one.
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre, 1));
    knob.mouseUp (harness::mouseEvent (knob, centre.translated (3.5f, 0.0f), {}, centre, 1));
    CHECK (on);

    // A press that ends with the knob disabled is not one.
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre, 1));
    knob.setEnabled (false);
    knob.mouseUp (harness::mouseEvent (knob, centre, {}, centre, 1));
    CHECK (on);
    knob.setEnabled (true);

    // A press by the right button is not one.
    knob.mouseDown (harness::mouseEvent (knob, centre, juce::ModifierKeys().withFlags (juce::ModifierKeys::rightButtonModifier), centre, 1));
    knob.mouseUp (harness::mouseEvent (knob, centre, {}, centre, 1));
    CHECK (on);

    // A press across a new toggle is not one.
    knob.mouseDown (harness::mouseEvent (knob, centre, held, centre, 1));
    knob.setPowerToggle ([&on] { return on; }, [&on] (bool now) { on = now; });
    knob.mouseUp (harness::mouseEvent (knob, centre, {}, centre, 1));
    CHECK (on);
}

TEST_CASE ("A knob's power toggle answers Return, not a disabled knob, needs both its functions, and its attachment makes one gesture a toggle")
{
    harness::OpenEditor<TestProcessor> host;
    staple::Knob knob (40.0f, "Drive");
    host.editor->addAndMakeVisible (knob);
    knob.setBounds (0, 0, knob.getIdealSize(), knob.getIdealSize());
    bool on = false;
    knob.setPowerToggle ([&on] { return on; }, [&on] (bool now) { on = now; });
    const auto centre = knob.getFaceCentre();

    // Return toggles it, as Space does.
    CHECK (knob.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (on);

    // A disabled knob answers neither Space nor Return.
    knob.setEnabled (false);
    click (knob, centre);
    CHECK (on);
    knob.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey));
    CHECK (on);
    knob.keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    CHECK (on);
    knob.setEnabled (true);

    // A half toggle is none: both functions are needed.
    knob.setPowerToggle ([] { return false; }, {});
    CHECK_FALSE (knob.hasPowerToggle());
    CHECK (knob.isPowerOn());
    click (knob, centre);
    CHECK (on);
    knob.togglePower();
    CHECK (on);

    // The attachment ties it to a bool parameter: one gesture per toggle.
    Gestures log;
    host.processor.addListener (&log);
    auto attachment = staple::attachPowerToggle (knob, host.parameter (TestProcessor::invertId));
    CHECK (knob.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (log.begun == 1);
    CHECK (log.open == 0);
    CHECK (host.parameter (TestProcessor::invertId).getValue() > 0.5f);
    attachment.reset();
    CHECK_FALSE (knob.hasPowerToggle());
    host.processor.removeListener (&log);
}

TEST_CASE ("A knob's end labels set its ideal size exactly: held in a standard knob's shadow, widening a tiny knob, deepening a refined one, at one end too")
{
    // Standard 40 px: the shadow (20 px margin) beats the labels (y 11 px, x 8.6 px).
    staple::Knob standard (40.0f, "Pitch");
    CHECK (standard.getIdealSize() == 80);
    standard.setEndLabels ({ "-12" }, { "+12" });
    CHECK (standard.getIdealSize() == 80);
    // Standard 10 px: the labels (x 0.78 * 5 + 13 - 5 = 11.9 px) beat the small shadow (11 px).
    staple::Knob tiny (10.0f, "Pitch");
    CHECK (tiny.getIdealSize() == 32);
    tiny.setEndLabels ({ "-12" }, { "+12" });
    CHECK (tiny.getIdealSize() == 34);
    // Refined 56 px: nothing marks (7.8 px) before, the labels (y 6 + 5 = 11 px) after.
    staple::Knob refined (56.0f, "Pitch");
    refined.setLook (staple::Knob::Look::refined);
    CHECK (refined.getIdealSize() == 72);
    refined.setEndLabels ({ "-12" }, { "+12" });
    CHECK (refined.getIdealSize() == 78);
    refined.setBounds (0, 0, 78, 78);
    const auto low = refined.endLabelCentre (true), high = refined.endLabelCentre (false);
    CHECK_THAT (low.x, WithinAbs (17.16f, 1.0e-3));
    CHECK_THAT (low.y, WithinAbs (73.0f, 1.0e-3));
    CHECK_THAT (high.x, WithinAbs (60.84f, 1.0e-3));
    CHECK_THAT (high.y, WithinAbs (73.0f, 1.0e-3));
    // One end alone deepens it the same way; no labels leaves it at its look's own margin.
    refined.setEndLabels ({ "0%" }, {});
    CHECK (refined.getIdealSize() == 78);
    refined.setEndLabels ({}, {});
    CHECK (refined.getIdealSize() == 72);
}

TEST_CASE ("Side buttons sit at exact places round a knob's face, wherever the knob is")
{
    juce::Component parent;
    parent.setBounds (0, 0, 400, 300);
    staple::Knob knob (50.0f, "Feedback");
    parent.addAndMakeVisible (knob);
    knob.setBounds (10, 20, 60, 60);

    staple::KnobSideButtons sides ("Invert Left", "Invert Right");

    // Face centre (30, 30), r 25: across = 25 * 0.85 + 9 + 2 = 32.25, down = 25 * 0.75 = 18.75.
    const auto leftCentre = sides.centreFor (knob, true);
    CHECK_THAT (leftCentre.x, WithinAbs (-2.25f, 1.0e-4));
    CHECK_THAT (leftCentre.y, WithinAbs (48.75f, 1.0e-4));
    const auto rightCentre = sides.centreFor (knob, false);
    CHECK_THAT (rightCentre.x, WithinAbs (62.25f, 1.0e-4));
    CHECK_THAT (rightCentre.y, WithinAbs (48.75f, 1.0e-4));

    sides.place (knob);
    CHECK (sides.left().getBounds() == juce::Rectangle<int> (-1, 60, 18, 18));
    CHECK (sides.right().getBounds() == juce::Rectangle<int> (63, 60, 18, 18));

    // A bigger knob further along: face centre (40, 40), r 36: across = 41.6, down = 27.
    staple::Knob big (72.0f);
    parent.addAndMakeVisible (big);
    big.setBounds (100, 50, 80, 80);

    const auto bigLeft = sides.centreFor (big, true);
    CHECK_THAT (bigLeft.x, WithinAbs (-1.6f, 1.0e-4));
    CHECK_THAT (bigLeft.y, WithinAbs (67.0f, 1.0e-4));
    const auto bigRight = sides.centreFor (big, false);
    CHECK_THAT (bigRight.x, WithinAbs (81.6f, 1.0e-4));
    CHECK_THAT (bigRight.y, WithinAbs (67.0f, 1.0e-4));

    sides.place (big);
    CHECK (sides.left().getBounds() == juce::Rectangle<int> (89, 108, 18, 18));
    CHECK (sides.right().getBounds() == juce::Rectangle<int> (173, 108, 18, 18));
}

TEST_CASE ("Side buttons toggle on a click, show a 12 px icon, and each sets and follows its own parameter")
{
    harness::OpenEditor<TestProcessor> host;
    staple::KnobSideButtons sides ("Invert Left", "Invert Right", staple::Icon::phaseInvert, staple::Icon::power);
    sides.attach (host.parameter (TestProcessor::invertId), host.parameter (TestProcessor::bypassId));

    CHECK (sides.left().getName() == "Invert Left");
    CHECK (sides.right().getName() == "Invert Right");
    CHECK (sides.left().getIcon() == staple::Icon::phaseInvert);
    CHECK (sides.right().getIcon() == staple::Icon::power);
    // A pair built with no icon of its own has phaseInvert on both.
    staple::KnobSideButtons defaultSides ("A", "B");
    CHECK (defaultSides.left().getIcon() == staple::Icon::phaseInvert);
    CHECK (defaultSides.right().getIcon() == staple::Icon::phaseInvert);

    CHECK_THAT (sides.left().getIconSide(), WithinAbs (12.0f, 1.0e-4));
    CHECK_THAT (sides.right().getIconSide(), WithinAbs (12.0f, 1.0e-4));
    CHECK (sides.left().getClickingTogglesState());
    CHECK (sides.right().getClickingTogglesState());

    // A click on the right button turns its own parameter on; the left button stays off.
    sides.right().setToggleState (true, juce::sendNotificationSync);
    CHECK (host.parameter (TestProcessor::bypassId).getValue() > 0.5f);
    CHECK (host.parameter (TestProcessor::invertId).getValue() < 0.5f);
    CHECK (sides.right().isLit());
    CHECK (! sides.left().isLit());

    // Set the invert parameter from outside, and the left button follows it.
    host.set (TestProcessor::invertId, 1.0f);
    host.settle();
    CHECK (sides.left().getToggleState());
}

TEST_CASE ("A Tap Label keeps a run through a pause of exactly its timeout, averages its last four intervals, and wraps its dots at eight")
{
    staple::TapLabel label ("Delay");
    label.setSize (100, 24);
    std::vector<double> reported;
    label.onTapped = [&reported] (double seconds) { reported.push_back (seconds); };

    label.tapAt (0.0);
    label.tapAt (1.0);
    label.tapAt (1.5);
    label.tapAt (2.0);
    label.tapAt (2.5);
    REQUIRE (reported.size() == 4);
    CHECK_THAT (reported[0], WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (reported[1], WithinAbs (0.75, 1.0e-9));
    CHECK_THAT (reported[2], WithinAbs (2.0 / 3.0, 1.0e-9));
    CHECK_THAT (reported[3], WithinAbs (0.625, 1.0e-9));

    // The sixth tap averages the last four intervals, letting the oldest tap go.
    label.tapAt (3.0);
    CHECK_THAT (reported.back(), WithinAbs (0.5, 1.0e-9));
    CHECK (label.tapsInRun() == 6);

    // A gap of exactly the timeout keeps the run.
    label.tapAt (5.0);
    CHECK (label.tapsInRun() == 7);
    CHECK_THAT (reported.back(), WithinAbs (0.875, 1.0e-9));

    // A gap past the timeout starts a new run, with no report for its single tap.
    label.tapAt (7.001);
    CHECK (label.tapsInRun() == 1);
    CHECK (reported.size() == 6);

    // Eight dots wrap round.
    staple::TapLabel dots ("Delay");
    dots.setSize (100, 24);
    for (int i = 0; i < 8; ++i)
        dots.tapAt (i * 0.1);
    CHECK (dots.litDots() == 8);
    dots.tapAt (0.8);
    CHECK (dots.litDots() == 1);
    for (int i = 9; i < 16; ++i)
        dots.tapAt (i * 0.1);
    CHECK (dots.litDots() == 8);
    dots.tapAt (1.6);
    CHECK (dots.litDots() == 1);
}

TEST_CASE ("A Tap Label shows TAP through a run, starts afresh when tapping comes back on, and taps only on a left click, Space or a press while enabled")
{
    staple::TapLabel label ("Delay");
    label.setSize (100, 24);
    std::vector<double> reported;
    label.onTapped = [&reported] (double seconds) { reported.push_back (seconds); };
    label.mouseEnter (harness::mouseEvent (label, { 50.0f, 8.0f }));
    label.tapAt (1.0);
    label.mouseExit (harness::mouseEvent (label, { 50.0f, 8.0f }));
    CHECK (label.shownText() == "Tap");

    // Tapping off clears the run: the plain name, no intercepts, and a tap on return starts afresh.
    label.setTapEnabled (false);
    CHECK (label.shownText() == "Delay");
    bool clicksSelf = true, clicksChildren = true;
    label.getInterceptsMouseClicks (clicksSelf, clicksChildren);
    CHECK_FALSE (clicksSelf);
    const auto count = reported.size();
    label.setTapEnabled (true);
    label.tapAt (1.5);
    CHECK (reported.size() == count);
    CHECK (label.tapsInRun() == 1);

    // A fresh label: only a left button taps.
    staple::TapLabel fresh ("Delay");
    fresh.setSize (100, 24);
    fresh.mouseDown (harness::mouseEvent (fresh, { 50.0f, 8.0f },
                                          juce::ModifierKeys().withFlags (juce::ModifierKeys::rightButtonModifier),
                                          juce::Point<float> (50.0f, 8.0f)));
    CHECK (fresh.tapsInRun() == 0);
    fresh.mouseDown (harness::mouseEvent (fresh, { 50.0f, 8.0f }, held, juce::Point<float> (50.0f, 8.0f)));
    CHECK (fresh.tapsInRun() == 1);

    // Disabled: no press, no Space, no accessibility press.
    fresh.setEnabled (false);
    const auto disabledTaps = fresh.tapsInRun();
    fresh.mouseDown (harness::mouseEvent (fresh, { 50.0f, 8.0f }, held, juce::Point<float> (50.0f, 8.0f)));
    CHECK (fresh.tapsInRun() == disabledTaps);
    CHECK (! fresh.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (fresh.tapsInRun() == disabledTaps);
    fresh.createAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::press);
    CHECK (fresh.tapsInRun() == disabledTaps);

    fresh.setEnabled (true);
    CHECK (fresh.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (fresh.tapsInRun() == disabledTaps + 1);
    CHECK (! fresh.keyPressed (juce::KeyPress ('a')));
    CHECK (fresh.tapsInRun() == disabledTaps + 1);
    auto handler = fresh.createAccessibilityHandler();
    CHECK (handler->getRole() == juce::AccessibilityRole::button);
    handler->getActions().invoke (juce::AccessibilityActionType::press);
    CHECK (fresh.tapsInRun() == disabledTaps + 2);

    // The name follows setNameText, in title and name, and shows as the text with no run and no hover.
    label.setNameText ("Time");
    CHECK (label.getTitle() == "Tap Time");
    CHECK (label.getName() == "Tap Time");
    staple::TapLabel plain ("Delay");
    plain.setSize (100, 24);
    plain.setNameText ("Time");
    CHECK (plain.shownText() == "Time");
}

TEST_CASE ("A Split Readout's cleared side shows and takes nothing, and typed values past the range land at its ends")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SplitReadout readout ("Delay");
    host.editor->addAndMakeVisible (readout);
    readout.setBounds (40, 200, 200, 18);
    readout.setSide (true, &host.parameter (TestProcessor::gainId), [] (double plain) { return juce::String (plain, 1); });
    readout.setSide (false, &host.parameter (TestProcessor::mixId), {}, [] (const juce::String& text) -> std::optional<double> {
        if (text == "less")
            return -5.0;
        if (text == "lots")
            return 500.0;
        return std::nullopt;
    });
    const auto l = readout.chipBounds (true), r = readout.chipBounds (false);
    CHECK (l.getWidth() == 44.0f);
    CHECK (l.getHeight() == 15.0f);
    CHECK (l.getY() == 0.0f);
    CHECK (r.getWidth() == 44.0f);
    CHECK (r.getHeight() == 15.0f);
    CHECK (r.getY() == 0.0f);

    CHECK (readout.typeInto (true, "99"));
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (30.0f, 1.0e-3));
    CHECK (readout.typeInto (true, "-99"));
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (-30.0f, 1.0e-3));
    CHECK (readout.typeInto (false, "less"));
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (0.0f, 1.0e-3));
    CHECK (readout.typeInto (false, "lots"));
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (1.0f, 1.0e-3));

    readout.setSide (true, nullptr);
    CHECK (readout.sideText (true) == "");
    CHECK (readout.chipBounds (true).isEmpty());
    CHECK_FALSE (readout.typeInto (true, "3"));
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (-30.0f, 1.0e-3));
    CHECK (readout.sideText (false) == host.parameter (TestProcessor::mixId).getCurrentValueAsText());
}

TEST_CASE ("A Split Readout's field opens only on a chip, shows the side's own reading, and Enter, Esc and a resize close it")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SplitReadout readout ("Delay");
    host.editor->addAndMakeVisible (readout);
    readout.setBounds (40, 200, 200, 18);
    readout.setSide (true, &host.parameter (TestProcessor::gainId), [] (double plain) { return juce::String (plain, 1); });
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    const auto l = readout.chipBounds (true);

    // A double-click on the name or on where a right chip would be opens nothing.
    const auto nameAt = juce::Point<float> { 100.0f, 7.0f };
    readout.mouseDoubleClick (harness::mouseEvent (readout, nameAt, held, nameAt, 2));
    CHECK (! readout.isTyping());
    const auto pastRight = 200.0f - l.getCentreX();
    const auto rightAt = juce::Point<float> { pastRight, l.getCentreY() };
    readout.mouseDoubleClick (harness::mouseEvent (readout, rightAt, held, rightAt, 2));
    CHECK (! readout.isTyping());

    // A double-click on the chip opens the field over it, holding the reading.
    readout.mouseDoubleClick (harness::mouseEvent (readout, l.getCentre(), held, l.getCentre(), 2));
    auto* field = dynamic_cast<juce::TextEditor*> (readout.getChildComponent (0));
    REQUIRE (field != nullptr);
    CHECK (field->getText() == "6.0");
    CHECK (field->getTitle() == "Gain");
    CHECK (field->getBounds() == l.expanded (4.0f, 1.0f).toNearestInt());

    field->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    CHECK (! readout.isTyping());
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (6.0f, 1.0e-3));

    // Reopen and type a new value, committed with Enter as one gesture.
    Gestures log;
    host.processor.addListener (&log);
    readout.mouseDoubleClick (harness::mouseEvent (readout, l.getCentre(), held, l.getCentre(), 2));
    field = dynamic_cast<juce::TextEditor*> (readout.getChildComponent (0));
    REQUIRE (field != nullptr);
    field->setText ("-12", false);
    field->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
    CHECK (! readout.isTyping());
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (-12.0f, 1.0e-3));
    CHECK (log.begun == 1);
    CHECK (log.open == 0);
    host.processor.removeListener (&log);

    // Reopen and resize: the field closes and the value stands.
    readout.mouseDoubleClick (harness::mouseEvent (readout, l.getCentre(), held, l.getCentre(), 2));
    REQUIRE (readout.isTyping());
    readout.setSize (220, 18);
    CHECK (! readout.isTyping());
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (-12.0f, 1.0e-3));

    // A side without a reading shows its own text; Esc leaves it alone.
    auto& mix = host.parameter (TestProcessor::mixId);
    readout.setSide (false, &mix);
    const auto r = readout.chipBounds (false);
    readout.mouseDoubleClick (harness::mouseEvent (readout, r.getCentre(), held, r.getCentre(), 2));
    field = dynamic_cast<juce::TextEditor*> (readout.getChildComponent (0));
    REQUIRE (field != nullptr);
    CHECK (field->getText() == mix.getCurrentValueAsText());
    field->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    CHECK (! readout.isTyping());
}

TEST_CASE ("Numeric faces use wheel typography at wheel sizes and keep small values legible")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::SharedResourcePointer<staple::Typefaces> fonts;
    namespace knobs = staple::tokens::knob::refined;
    for (auto diameter : { knobs::wheelCompact, knobs::wheel })
    {
        const auto face = staple::numericFaceFont (diameter, diameter - 20.0f);
        CHECK (face == staple::wheelValueFont (diameter));
        CHECK_THAT (face.getHeightInPoints(), WithinAbs (diameter * knobs::wheelValue, 0.001));
        CHECK (staple::textWidth (face, "-60.0 dB") < diameter - 20.0f);
    }
    CHECK_THAT (staple::numericFaceFont (50, 34).getHeightInPoints(), WithinAbs (staple::tokens::size::fs4, 0.001));
    CHECK_THAT (staple::numericFaceFont (76, 60).getHeightInPoints(), WithinAbs (staple::tokens::size::dialValue, 0.001));
}

TEST_CASE ("An Arc Slider takes presses along an arc that starts at or before 12 o'clock, and a band's half width past its ends")
{
    auto onArc = [] (staple::ArcSlider& arc, float degrees) {
        return arc.isOnArc (arc.getFaceCentre().getPointOnCircumference (arc.getRadius(), juce::degreesToRadians (degrees)));
    };

    // An arc of -60 to 60: the slack past each end, below 0 and above 0.
    staple::ArcSlider arc60 (36.0f, -60.0f, 60.0f);
    arc60.setBounds (0, 0, arc60.idealSize(), arc60.idealSize());
    CHECK (onArc (arc60, -30.0f));
    CHECK (onArc (arc60, -59.0f));
    CHECK (onArc (arc60, 0.0f));
    CHECK (onArc (arc60, 30.0f));
    CHECK (onArc (arc60, 59.0f));
    CHECK_FALSE (onArc (arc60, -75.0f));
    CHECK_FALSE (onArc (arc60, 90.0f));
    CHECK_FALSE (onArc (arc60, 180.0f));

    // An arc of 0 to 90: the slack past the low end, a touch left of 12 o'clock.
    staple::ArcSlider arc0 (36.0f, 0.0f, 90.0f);
    arc0.setBounds (0, 0, arc0.idealSize(), arc0.idealSize());
    CHECK (onArc (arc0, -5.0f));
    CHECK (onArc (arc0, -10.0f));
    CHECK_FALSE (onArc (arc0, -12.0f));
    CHECK (onArc (arc0, 45.0f));
    CHECK (onArc (arc0, 95.0f));

    // An arc of 300 to 420 (past 360): past its low end, at its middle, and past its high end.
    staple::ArcSlider arc300 (36.0f, 300.0f, 420.0f);
    arc300.setBounds (0, 0, arc300.idealSize(), arc300.idealSize());
    CHECK (onArc (arc300, 30.0f));
    CHECK (onArc (arc300, 59.0f));
    CHECK (onArc (arc300, 70.0f));
    CHECK (onArc (arc300, 350.0f));
    CHECK_FALSE (onArc (arc300, 180.0f));

    // The shipped arc of 215 to 325: false/true/true/true/false/false at 200/204/270/336/337/0.
    staple::ArcSlider arc215 (36.0f, 215.0f, 325.0f);
    arc215.setBounds (0, 0, arc215.idealSize(), arc215.idealSize());
    CHECK_FALSE (onArc (arc215, 200.0f));
    CHECK (onArc (arc215, 204.0f));
    CHECK (onArc (arc215, 270.0f));
    CHECK (onArc (arc215, 336.0f));
    CHECK_FALSE (onArc (arc215, 337.0f));
    CHECK_FALSE (onArc (arc215, 0.0f));
}
