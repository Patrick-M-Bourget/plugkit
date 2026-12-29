// The Wheel (plugkit#345), a strip's centre knob as Pro-R 2's Space wheel, against plugkit's test editor
// (TestProcessor.h): its Gain stands in for the wheel's parameter (reverb1's Decay), Mix for the satellite's (Size) and
// Stereo Placement for the choice dots' (Space).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <memory>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;

namespace
{

// The test editor with a Wheel on Gain added to it, with a satellite on Mix and dots on Stereo Placement where asked.
struct Editor : harness::OpenEditor<TestProcessor>
{
    std::unique_ptr<staple::Wheel> wheel;

    explicit Editor (bool full = true)
    {
        wheel = std::make_unique<staple::Wheel> (parameter (TestProcessor::gainId), "Gain", staple::tokens::knob::wheel,
                                                 [] (double plain) { return juce::String (plain, 1) + " dB"; }, "How loud");
        if (full)
        {
            wheel->setSatellite (parameter (TestProcessor::mixId), "Mix", [] (double plain) { return juce::String (juce::roundToInt (plain)) + "%"; },
                                 "Dry to wet");
            wheel->setChoiceDots (parameter (TestProcessor::placementId), "Where it plays");
        }
        editor->addAndMakeVisible (*wheel);
        wheel->setBounds (40, 200, wheel->idealWidth(), wheel->idealHeight());
        settle();
    }

    ~Editor()
    {
        editor->removeChildComponent (wheel.get());
        wheel.reset();
    }
};

} // namespace

TEST_CASE ("A wheel shows its value, its name under it, and its help; alone it is its knob's ideal size")
{
    Editor host (false);
    auto& wheel = *host.wheel;
    CHECK (wheel.valueText() == "0.0 dB");
    CHECK (wheel.knob().tooltipValue() == "0.0 dB");
    CHECK (wheel.labelText() == "Gain");
    CHECK (wheel.knob().getDiameter() == staple::tokens::knob::wheel);
    CHECK (staple::helpAt (&wheel.knob()) == staple::Help { "Gain", "How loud" });
    CHECK (wheel.satellite() == nullptr);
    CHECK (wheel.choiceDots() == nullptr);
    CHECK (wheel.idealWidth() == wheel.knob().getIdealSize());
    CHECK (wheel.labelTop() == wheel.knob().getBottom() + staple::Wheel::gap);
    CHECK (wheel.idealHeight() == wheel.labelTop() + staple::Wheel::labelHeight);
    host.set (TestProcessor::gainId, 6.0f);
    host.settle();
    CHECK (wheel.valueText() == "6.0 dB");
    // The knob sets its parameter.
    wheel.knob().setValue (wheel.knob().getMinimum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::gainId).getValue(), WithinAbs (0.0, 1.0e-6));
}

TEST_CASE ("A wheel put on another parameter reads it, sets it and is named for it, and leaves the first alone")
{
    Editor host (false);
    auto& wheel = *host.wheel;
    host.set (TestProcessor::gainId, 6.0f);
    host.set (TestProcessor::mixId, 40.0f);
    host.settle();
    wheel.setParameter (host.parameter (TestProcessor::mixId), [] (double plain) { return juce::String (juce::roundToInt (plain)) + "%"; },
                        "Dry to wet");
    host.settle();
    CHECK (&wheel.currentParameter() == &host.parameter (TestProcessor::mixId));
    CHECK (wheel.valueText() == "40%");
    CHECK (wheel.knob().getTitle() == host.parameter (TestProcessor::mixId).getName (64));
    CHECK (staple::helpAt (&wheel.knob()) == staple::Help { host.parameter (TestProcessor::mixId).getName (64), "Dry to wet" });
    // The knob follows its new parameter and sets it; the old one keeps its value.
    CHECK_THAT (wheel.knob().getValue(), WithinAbs (40.0, 1.0e-3));
    wheel.knob().setValue (wheel.knob().getMinimum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (host.parameter (TestProcessor::gainId).convertFrom0to1 (host.parameter (TestProcessor::gainId).getValue()), WithinAbs (6.0, 1.0e-3));
    // The name under it stays the wheel's own.
    CHECK (wheel.labelText() == "Gain");
}

TEST_CASE ("Changing a knob target mid-drag leaves the incoming parameter alone")
{
    Editor host (false);
    host.set (TestProcessor::mixId, 40.0f);
    auto& target = host.parameter (TestProcessor::mixId);
    const auto check = [&] (staple::Knob& knob, auto rebind) {
        const auto down = knob.getFaceCentre();
        const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
        knob.mouseDown (harness::mouseEvent (knob, down, mods));
        knob.mouseDrag (harness::mouseEvent (knob, down.translated (0, -20), mods, down));
        const auto original = host.value (TestProcessor::gainId);
        REQUIRE (original > 0.0f);
        rebind();
        const auto move = harness::mouseEvent (knob, down.translated (0, -45), mods, down);
        knob.mouseDrag (move);
        knob.mouseUp (move);
        CHECK (host.value (TestProcessor::gainId) == original);
        CHECK_THAT (host.value (TestProcessor::mixId), WithinAbs (40.0, 1.0e-3));
    };
    SECTION ("Wheel")
    {
        check (host.wheel->knob(), [&] { host.wheel->setParameter (target); });
    }
    SECTION ("Labelled knob")
    {
        staple::LabelledKnob dial (host.parameter (TestProcessor::gainId), "Gain", 48.0f);
        host.editor->addAndMakeVisible (dial);
        dial.setBounds (20, 20, 100, 100);
        check (dial.knob(), [&] { dial.retarget (target); });
    }
}

TEST_CASE ("A wheel's satellite sits on its rim at the upper right and sets its own parameter")
{
    Editor host;
    auto& wheel = *host.wheel;
    auto* satellite = wheel.satellite();
    REQUIRE (satellite != nullptr);
    CHECK (satellite->getDiameter() == staple::tokens::knob::small);
    const auto centre = wheel.faceCentre();
    const auto at = satellite->getBounds().toFloat().getCentre();
    // Upper right, its face sunk into the wheel's rim, and inside the wheel's bounds.
    CHECK (at.x > centre.x);
    CHECK (at.y < centre.y);
    const float distance = at.getDistanceFrom (centre);
    CHECK (distance < wheel.knob().getFaceRadius() + staple::tokens::knob::small / 2.0f);
    CHECK (distance > wheel.knob().getFaceRadius());
    CHECK (wheel.getLocalBounds().contains (satellite->getBounds()));
    CHECK (satellite->getTitle() == host.parameter (TestProcessor::mixId).getName (64));
    CHECK (staple::helpAt (satellite) == staple::Help { satellite->getTitle(), "Dry to wet" });
    CHECK (satellite->tooltipValue() == "100%");
    satellite->setValue (satellite->getMinimum(), juce::sendNotificationSync);
    CHECK_THAT (host.parameter (TestProcessor::mixId).getValue(), WithinAbs (0.0, 1.0e-6));
    CHECK (wheel.satelliteValueText() == "0%");
    // The wheel's own parameter is untouched.
    CHECK (wheel.valueText() == "0.0 dB");
}

TEST_CASE ("A wheel's dots sit round its upper left, one per choice, and a click on one picks it as one gesture")
{
    Editor host;
    auto& wheel = *host.wheel;
    auto* dots = wheel.choiceDots();
    REQUIRE (dots != nullptr);
    auto& placement = host.parameter (TestProcessor::placementId);
    CHECK (dots->count() == placement.getAllValueStrings().size());
    CHECK (dots->chosen() == 0);
    const auto centre = wheel.faceCentre();
    for (int i = 0; i < dots->count(); ++i)
    {
        CAPTURE (i);
        const auto dot = dots->centreOf (i);
        CHECK (dot.x < centre.x);
        CHECK (dot.y < centre.y);
        CHECK (dot.getDistanceFrom (centre) > wheel.knob().getFaceRadius());
        CHECK (wheel.getLocalBounds().toFloat().contains (dot));
    }
    // Only the dots take presses: the face under the dots' bounds stays the knob's.
    CHECK (dots->hitTest (juce::roundToInt (dots->centreOf (2).x), juce::roundToInt (dots->centreOf (2).y)));
    CHECK_FALSE (dots->hitTest (juce::roundToInt (centre.x), juce::roundToInt (centre.y)));
    CHECK (wheel.getComponentAt (centre.roundToInt()) == &wheel.knob());

    auto& history = host.processor.editHistory();
    const int steps = history.undoSteps();
    dots->mouseDown (harness::mouseEvent (*dots, dots->centreOf (3), juce::ModifierKeys::leftButtonModifier));
    host.settle();
    CHECK (dots->chosen() == 3);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 3);
    CHECK (history.undoSteps() == steps + 1);
    // The host's change shows.
    host.set (TestProcessor::placementId, 1.0f);
    host.settle();
    CHECK (dots->chosen() == 1);
    CHECK (dots->chosenName() == placement.getAllValueStrings()[1]);
    CHECK (staple::helpAt (dots) == staple::Help { placement.getName (64), "Where it plays" });
}

TEST_CASE ("Tab reaches a wheel's knob, then its satellite, then its dots; the arrows step the dots; each reads to a screen reader")
{
    Editor host;
    auto& wheel = *host.wheel;
    auto& dots = *wheel.choiceDots();
    juce::KeyboardFocusTraverser traverser;
    const auto all = traverser.getAllComponents (host.editor.get());
    const auto at = [&all] (juce::Component* c) { return std::find (all.begin(), all.end(), c) - all.begin(); };
    REQUIRE (at (&wheel.knob()) < static_cast<std::ptrdiff_t> (all.size()));
    CHECK (at (&wheel.knob()) < at (wheel.satellite()));
    CHECK (at (wheel.satellite()) < at (&dots));
    CHECK (at (&dots) < static_cast<std::ptrdiff_t> (all.size()));

    CHECK (dots.getWantsKeyboardFocus());
    // The keys as the focused dots take them (headless runners give no window focus, so straight to the dots).
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (dots.chosen() == 1);
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (dots.chosen() == 2);
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (dots.chosen() == 1);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 1);
    CHECK_FALSE (dots.keyPressed (juce::KeyPress ('a')));
    // At either end the arrows stay there.
    for (int i = 0; i < 8; ++i)
        dots.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
    CHECK (dots.chosen() == 0);

    auto& placement = host.parameter (TestProcessor::placementId);
    // Made here, as a screen reader's request makes it (headless runners make none of their own).
    const auto handler = dots.createAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::slider);
    CHECK (handler->getTitle() == placement.getName (64));
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == placement.getAllValueStrings()[0]);
    handler->getValueInterface()->setValue (2.0);
    CHECK (dots.chosen() == 2);
    CHECK (wheel.knob().getTitle() == host.parameter (TestProcessor::gainId).getName (64));
    CHECK (wheel.satellite()->getTitle() == host.parameter (TestProcessor::mixId).getName (64));
}

TEST_CASE ("Wheel dots take a press up to half their hit size from a centre, and a screen reader's text picks a choice by name")
{
    Editor host (false);
    staple::WheelDots dots (host.parameter (TestProcessor::placementId));
    dots.setCentres ({ { 10, 10 }, { 40, 10 }, { 70, 10 }, { 100, 10 }, { 130, 10 } });
    host.set (TestProcessor::placementId, 2.0f);
    host.settle();
    CHECK (dots.chosen() == 2);
    dots.pick (2);
    dots.mouseDown (harness::mouseEvent (dots, dots.centreOf (1), juce::ModifierKeys::rightButtonModifier));
    CHECK (dots.chosen() == 2);
    dots.pick (3);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 3);
    // A press exactly half a hit-size from a dot's centre takes it; one beyond takes nothing.
    dots.mouseDown (harness::mouseEvent (dots, { 17.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK (dots.chosen() == 0);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 0);
    dots.mouseDown (harness::mouseEvent (dots, { 47.5f, 10.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK (dots.chosen() == 0);
    dots.mouseDown (harness::mouseEvent (dots, { 40.0f, 3.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK (dots.chosen() == 1);
    // The arrows and the screen reader carry a pick past either end to the end itself.
    dots.pick (-3);
    CHECK (dots.chosen() == 0);
    dots.pick (99);
    CHECK (dots.chosen() == 4);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 4);
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (dots.chosen() == 4);
    // A screen reader's text picks a choice by its name, ignoring case, and an unknown name changes nothing.
    const auto handler = dots.createAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    handler->getValueInterface()->setValueAsString ("mid");
    CHECK (dots.chosen() == 3);
    handler->getValueInterface()->setValueAsString ("Nowhere");
    CHECK (dots.chosen() == 3);
    handler->getValueInterface()->setValueAsString ("SIDE");
    CHECK (dots.chosen() == 4);
    CHECK (handler->getValueInterface()->getCurrentValue() == 4.0);
    const auto range = handler->getValueInterface()->getRange();
    CHECK (range.getMinimumValue() == 0.0);
    CHECK (range.getMaximumValue() == 4.0);
    CHECK (range.getInterval() == 1.0);
}

TEST_CASE ("A wheel put on another parameter with no reading reads its text, keeps its satellite and dots, and its accent reaches a satellite made later")
{
    {
        Editor host;
        auto& wheel = *host.wheel;
        auto* satellite = wheel.satellite();
        const auto satelliteBounds = satellite->getBounds();
        const int dotsChosen = wheel.choiceDots()->chosen();
        wheel.setParameter (host.parameter (TestProcessor::depthId));
        host.settle();
        auto& depth = host.parameter (TestProcessor::depthId);
        CHECK (wheel.valueText() == depth.getText (depth.getValue(), 64));
        CHECK (wheel.knob().tooltipValue() == depth.getText (depth.getValue(), 64));
        CHECK (wheel.satellite() == satellite);
        CHECK (wheel.satellite()->getTitle() == host.parameter (TestProcessor::mixId).getName (64));
        CHECK (wheel.satellite()->getBounds() == satelliteBounds);
        CHECK (wheel.choiceDots()->count() == 5);
        CHECK (wheel.choiceDots()->chosen() == dotsChosen);
    }
    {
        Editor host (false);
        auto& wheel = *host.wheel;
        wheel.setAccent (juce::Colours::red);
        wheel.setSatellite (host.parameter (TestProcessor::mixId), "Mix");
        CHECK (wheel.satellite()->getArcColour() == juce::Colours::red);
        CHECK (wheel.knob().getArcColour() == juce::Colours::red);
        wheel.setAccent (juce::Colours::green);
        CHECK (wheel.satellite()->getArcColour() == juce::Colours::green);
        CHECK (wheel.knob().getArcColour() == juce::Colours::green);
    }
}

TEST_CASE ("A ring on a wheel's knob comes after the knob in Tab's order, the satellite and dots sitting outside its lane")
{
    Editor host;
    auto& wheel = *host.wheel;
    const float satelliteBefore = wheel.satellite()->getBounds().toFloat().getCentre().getDistanceFrom (wheel.faceCentre());
    staple::ParameterRing ring (wheel.knob(), host.parameter (TestProcessor::depthId));
    wheel.addRing (ring);
    wheel.setSize (wheel.idealWidth(), wheel.idealHeight());
    host.settle();
    CHECK (ring.getBounds() == wheel.knob().getBounds());
    CHECK (ring.isShowing());
    const auto centre = wheel.faceCentre();
    const float lane = wheel.knob().getFaceRadius() + staple::tokens::knob::ringOffset + staple::tokens::knob::ringLane / 2.0f;
    const float satelliteAt = wheel.satellite()->getBounds().toFloat().getCentre().getDistanceFrom (centre);
    CHECK (satelliteAt > satelliteBefore);
    CHECK (satelliteAt - staple::tokens::knob::small / 2.0f > lane);
    for (int i = 0; i < wheel.choiceDots()->count(); ++i)
        CHECK (wheel.choiceDots()->centreOf (i).getDistanceFrom (centre) - staple::tokens::knob::wheelDotChosen / 2.0f > lane);
    CHECK (wheel.getLocalBounds().contains (wheel.satellite()->getBounds()));
    juce::KeyboardFocusTraverser traverser;
    const auto all = traverser.getAllComponents (host.editor.get());
    const auto at = [&all] (juce::Component* c) { return std::find (all.begin(), all.end(), c) - all.begin(); };
    CHECK (at (&wheel.knob()) < at (&ring));
    CHECK (at (&ring) < at (wheel.satellite()));
    CHECK (at (wheel.satellite()) < at (wheel.choiceDots()));
    wheel.removeChildComponent (&ring);
}

TEST_CASE ("A wheel's satellite and dots sit at their exact places, and alone the knob's shadow decides its size")
{
    Editor host;
    auto& wheel = *host.wheel;
    // Alone: every reach is under the knob's own 63, so its ideal size decides the wheel's.
    CHECK (wheel.idealWidth() == 126); // 86 + 2 x (14 + 6)
    CHECK (wheel.labelTop() == 130);   // 63 + 63 + 4
    CHECK (wheel.idealHeight() == 146); // 130 + 16
    CHECK (wheel.knob().getBounds() == juce::Rectangle<int> (0, 0, 126, 126));
    CHECK_THAT (wheel.faceCentre().x, WithinAbs (63.0, 0.01));
    CHECK_THAT (wheel.faceCentre().y, WithinAbs (63.0, 0.01));
    // The satellite at 46 px (43 + 30 x 0.1), its centre rounded to an int.
    CHECK (wheel.satellite()->getBounds() == juce::Rectangle<int> (70, 5, 52, 52));
    // Dots at 52 px (43 + 9).
    auto& dots = *wheel.choiceDots();
    CHECK_THAT (dots.centreOf (0).x, WithinAbs (11.379, 0.01));
    CHECK_THAT (dots.centreOf (0).y, WithinAbs (56.734, 0.01));
    CHECK_THAT (dots.centreOf (2).x, WithinAbs (23.933, 0.01));
    CHECK_THAT (dots.centreOf (2).y, WithinAbs (28.681, 0.01));
    CHECK_THAT (dots.centreOf (4).x, WithinAbs (50.135, 0.01));
    CHECK_THAT (dots.centreOf (4).y, WithinAbs (12.617, 0.01));
}

TEST_CASE ("With a ring, a wheel's satellite decides its width and height, its right edge on the wheel's")
{
    Editor host;
    auto& wheel = *host.wheel;
    staple::ParameterRing ring (wheel.knob(), host.parameter (TestProcessor::depthId));
    wheel.addRing (ring);
    wheel.setSize (wheel.idealWidth(), wheel.idealHeight());
    host.settle();
    // A ring's reach is 16, under the face's 43; the satellite's at 78 px (63 + 30 x 0.5) decides.
    CHECK (wheel.idealWidth() == 164); // ceil(2 x (78 x sin(0.8) + 26)) = ceil(163.908)
    CHECK (wheel.labelTop() == 148);   // 81 + 63 + 4
    CHECK (wheel.idealHeight() == 164); // 148 + 16
    CHECK (wheel.knob().getBounds() == juce::Rectangle<int> (19, 18, 126, 126));
    CHECK_THAT (wheel.faceCentre().x, WithinAbs (82.0, 0.01));
    CHECK_THAT (wheel.faceCentre().y, WithinAbs (81.0, 0.01));
    // The satellite at 78 px (63 + 30 x 0.5); its right edge lands on the wheel's.
    CHECK (wheel.satellite()->getBounds() == juce::Rectangle<int> (112, 1, 52, 52));
    CHECK (wheel.satellite()->getRight() == wheel.getWidth());
    // Dots at 72 px (63 + 9).
    auto& dots = *wheel.choiceDots();
    CHECK_THAT (dots.centreOf (0).x, WithinAbs (10.525, 0.01));
    CHECK_THAT (dots.centreOf (0).y, WithinAbs (72.324, 0.01));
    CHECK_THAT (dots.centreOf (4).x, WithinAbs (64.187, 0.01));
    CHECK_THAT (dots.centreOf (4).y, WithinAbs (11.238, 0.01));
    wheel.removeChildComponent (&ring);
}

TEST_CASE ("Wheel readouts fit the complete name of every Delay note")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::SharedResourcePointer<staple::Typefaces> fonts;
    constexpr float diameter = staple::tokens::knob::refined::wheelCompact;
    harness::paintImage (144, 144, [&] (juce::Graphics& g) {
        for (const auto& label : plugkit::ui::valueText::noteValueNames (24))
        {
            CAPTURE (label.toStdString());
            staple::paintWheelReadout (g, { 72, 72 }, diameter, juce::Colours::white, label, {});
            CHECK (staple::textWidth (g.getCurrentFont(), label) <= diameter * 0.8f);
        }
        staple::paintWheelReadout (g, { 72, 72 }, diameter, juce::Colours::white, "2.40 s", {});
        CHECK (g.getCurrentFont() == staple::wheelValueFont (diameter));
    });
}

// Renders a wheel with its satellite and dots, and one alone, for checking by hand (harness::writeSnapshot): wheel-full
// and wheel-alone, at 2x, each on the window's background with nothing else round it.
TEST_CASE ("Wheel snapshots: with its satellite and dots, and alone", "[.screens]")
{
    const auto write = [] (staple::Wheel& wheel, const char* name) {
        constexpr int margin = 20;
        const auto image = harness::paintImage ((wheel.getWidth() + 2 * margin) * 2, (wheel.getHeight() + 2 * margin) * 2, [&] (juce::Graphics& g) {
            g.fillAll (staple::tokens::colour::bg0);
            g.addTransform (juce::AffineTransform::scale (2.0f).translated (2.0f * margin, 2.0f * margin));
            wheel.paintEntireComponent (g, false);
        });
        harness::writeSnapshot (image, name);
    };
    {
        Editor host;
        host.set (TestProcessor::placementId, 2.0f);
        host.set (TestProcessor::mixId, 60.0f);
        host.set (TestProcessor::gainId, 4.5f);
        host.settle (200);
        write (*host.wheel, "wheel-full");
    }
    {
        Editor host (false);
        host.settle (200);
        write (*host.wheel, "wheel-alone");
    }
    {
        // Stop dots half way between the third and fourth stops, as reverb1's Space between Hall and Plate.
        Editor host (false);
        juce::AudioParameterFloat space (juce::ParameterID { "space", 1 }, "Space", juce::NormalisableRange<float> { 0.0f, 3.0f }, 2.4f,
                                         juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float, int) {
                                             return juce::String ("Hall 40% Plate");
                                         }));
        host.wheel->setStopDots (space, { "Room", "Chamber", "Hall", "Plate" });
        host.wheel->setBounds (40, 200, host.wheel->idealWidth(), host.wheel->idealHeight());
        host.settle (200);
        write (*host.wheel, "wheel-stops-between");
        host.editor->removeChildComponent (host.wheel.get());
        host.wheel.reset();
    }
}

TEST_CASE ("Corner icons sit on the wheel's diagonals outside its rim, widen it to hold them, and come after its dots in Tab's order")
{
    Editor host (false);
    auto& wheel = *host.wheel;
    const int widthBefore = wheel.idealWidth();
    staple::IconButton freeze ("Freeze", staple::Icon::freeze), sync ("Sync", staple::Icon::sync), tap ("Tap", staple::Icon::tap),
        mode ("Mode", staple::Icon::restart);
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::upperLeft, &freeze));
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::upperRight, &sync));
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::lowerRight, &mode));
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, &tap));
    wheel.setSize (wheel.idealWidth(), wheel.idealHeight());
    CHECK (wheel.idealWidth() >= widthBefore); // on a large wheel the corners fit in its knob's square

    const auto centre = wheel.faceCentre();
    const float rim = wheel.knob().getFaceRadius();
    for (auto [corner, button] : { std::pair { staple::Wheel::Corner::upperLeft, &freeze }, std::pair { staple::Wheel::Corner::upperRight, &sync },
                                   std::pair { staple::Wheel::Corner::lowerRight, &mode }, std::pair { staple::Wheel::Corner::lowerLeft, &tap } })
    {
        CHECK (wheel.cornerIcon (corner) == button);
        CHECK (button->getParentComponent() == &wheel);
        const auto at = button->getBounds().toFloat().getCentre();
        CHECK_THAT (at.getDistanceFrom (wheel.cornerCentre (corner)), WithinAbs (0.0, 1.0));
        // On the diagonal, its square clear of the face, and inside the wheel.
        CHECK_THAT (std::abs (at.x - centre.x) - std::abs (at.y - centre.y), WithinAbs (0.0, 1.5));
        CHECK (at.getDistanceFrom (centre) - staple::Wheel::cornerSide / 2.0f >= rim);
        CHECK (wheel.getLocalBounds().contains (button->getBounds()));
        // Above the name line.
        CHECK (button->getBottom() <= wheel.labelTop() + 1);
    }
    CHECK (freeze.getX() < centre.x);
    CHECK (sync.getX() > centre.x);
    CHECK (tap.getY() > centre.y);
    CHECK (freeze.getExplicitFocusOrder() < sync.getExplicitFocusOrder());
    CHECK (sync.getExplicitFocusOrder() < mode.getExplicitFocusOrder());
    CHECK (mode.getExplicitFocusOrder() < tap.getExplicitFocusOrder());
    CHECK (wheel.knob().getExplicitFocusOrder() < freeze.getExplicitFocusOrder());

    // Cleared, it goes.
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, nullptr));
    CHECK (tap.getParentComponent() == nullptr);
    CHECK (wheel.cornerIcon (staple::Wheel::Corner::lowerLeft) == nullptr);
    for (auto corner : { staple::Wheel::Corner::upperLeft, staple::Wheel::Corner::upperRight, staple::Wheel::Corner::lowerRight })
        wheel.setCornerIcon (corner, nullptr);
}

TEST_CASE ("A corner the satellite or the dots take is refused")
{
    Editor host;
    auto& wheel = *host.wheel;
    staple::IconButton a ("A", staple::Icon::freeze), b ("B", staple::Icon::sync);
    CHECK_FALSE (wheel.setCornerIcon (staple::Wheel::Corner::upperRight, &a));
    CHECK_FALSE (wheel.setCornerIcon (staple::Wheel::Corner::upperLeft, &b));
    CHECK (a.getParentComponent() == nullptr);
    CHECK (wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, &a));
    wheel.setCornerIcon (staple::Wheel::Corner::lowerLeft, nullptr);
}

TEST_CASE ("A name component takes the name line's place, at its height, and the wheel stops drawing its name")
{
    Editor host (false);
    auto& wheel = *host.wheel;
    const int heightBefore = wheel.idealHeight();
    juce::Component line;
    wheel.setNameComponent (&line, 24);
    wheel.setSize (wheel.idealWidth(), wheel.idealHeight());
    CHECK (wheel.nameComponent() == &line);
    CHECK (wheel.idealHeight() == heightBefore + 24 - staple::Wheel::labelHeight);
    CHECK (line.getBounds() == juce::Rectangle<int> (0, wheel.labelTop(), wheel.getWidth(), 24));
    wheel.setNameComponent (nullptr);
    CHECK (line.getParentComponent() == nullptr);
    CHECK (wheel.idealHeight() == heightBefore);
}

TEST_CASE ("Stop dots on a float parameter: a click jumps to a stop, a drag moves between stops as one gesture, the arrows step to the next stop")
{
    Editor host (false);
    auto& wheel = *host.wheel;
    // reverb1's stepless Space: 0 Room to 3 Plate, each whole value a stop.
    juce::AudioParameterFloat space (juce::ParameterID { "space", 1 }, "Space", juce::NormalisableRange<float> { 0.0f, 3.0f }, 2.0f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) {
                                         return juce::String (value, 2);
                                     }));
    struct Gestures final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { (starting ? begun : ended)++; }
        int begun = 0, ended = 0;
    } gestures;
    space.addListener (&gestures);
    wheel.setStopDots (space, { "Room", "Chamber", "Hall", "Plate" }, "The kind of space");
    host.settle();
    auto& dots = *wheel.choiceDots();
    REQUIRE (dots.hasStops());
    CHECK (dots.count() == 4);
    CHECK (dots.chosen() == 2);
    CHECK (dots.position() == 2.0f);
    CHECK (dots.currentName() == "2.00");

    // A click on a dot jumps to its stop, one gesture.
    dots.mouseDown (harness::mouseEvent (dots, dots.centreOf (0), juce::ModifierKeys::leftButtonModifier));
    dots.mouseUp (harness::mouseEvent (dots, dots.centreOf (0)));
    CHECK (space.get() == 0.0f);
    CHECK (gestures.begun == 1);
    CHECK (gestures.ended == 1);

    // A drag from it to half way between the second and third dots lands between them, as one more gesture.
    const auto between = dots.centreOf (1) + (dots.centreOf (2) - dots.centreOf (1)) * 0.5f;
    CHECK_THAT (dots.positionAt (between), WithinAbs (1.5, 1.0e-3));
    const auto down = harness::mouseEvent (dots, dots.centreOf (0), juce::ModifierKeys::leftButtonModifier);
    dots.mouseDown (down);
    const auto drag = harness::mouseEvent (dots, between, juce::ModifierKeys::leftButtonModifier, dots.centreOf (0));
    dots.mouseDrag (drag);
    dots.mouseUp (drag);
    CHECK_THAT (space.get(), WithinAbs (1.5, 1.0e-3));
    CHECK_THAT (dots.position(), WithinAbs (1.5, 1.0e-3));
    CHECK (dots.chosen() == 2);
    CHECK (gestures.begun == gestures.ended);
    CHECK (gestures.begun == 2); // the press on the dot already chosen changes nothing; the drag is one gesture

    // A different starting stop must not create a separate undo step.
    const auto right = juce::ModifierKeys::rightButtonModifier;
    dots.mouseDown (harness::mouseEvent (dots, dots.centreOf (3), right));
    dots.mouseDrag (harness::mouseEvent (dots, between, right, dots.centreOf (3)));
    dots.mouseUp (drag);
    CHECK (gestures.begun == 2);
    dots.mouseDown (down);
    CHECK (space.get() == 0.0f);
    dots.mouseDrag (drag);
    dots.mouseUp (drag);
    CHECK (gestures.begun == 3);
    CHECK (gestures.ended == 3);
    CHECK_THAT (space.get(), WithinAbs (1.5, 1.0e-3));

    // The arrows step to the next stop up or down from where it is.
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (space.get() == 2.0f);
    space.setValueNotifyingHost (space.convertTo0to1 (1.5f));
    host.settle();
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (space.get() == 1.0f);
    // The host's value shows, and a screen reader reads the parameter's text.
    space.setValueNotifyingHost (space.convertTo0to1 (2.25f));
    host.settle();
    CHECK_THAT (dots.position(), WithinAbs (2.25, 1.0e-3));
    auto handler = dots.createAccessibilityHandler();
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "2.25");
    // The handler, then the wheel and its dots, go before the parameter they hold does.
    handler.reset();
    host.editor->removeChildComponent (host.wheel.get());
    host.wheel.reset();
    space.removeListener (&gestures);
}

TEST_CASE ("Stop dots step to the next stop from on or between stops, stay at either end with no gesture, and a screen reader sets any value between")
{
    Editor host (false);
    struct Gestures final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { (starting ? begun : ended)++; }
        int begun = 0, ended = 0;
    } gestures;
    juce::AudioParameterFloat space (juce::ParameterID { "space", 1 }, "Space", juce::NormalisableRange<float> { 0.0f, 3.0f }, 2.0f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) {
                                         return juce::String (value, 2);
                                     }));
    space.addListener (&gestures);
    staple::WheelDots dots (space, { "Room", "Chamber", "Hall", "Plate" });
    dots.setCentres ({ { 10, 10 }, { 40, 10 }, { 70, 10 }, { 100, 10 } });

    // At 2.0, the right arrow steps to 3.0, as one gesture; a second right arrow, at the end, makes nothing.
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (space.get() == 3.0f);
    CHECK (gestures.begun == 1);
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (space.get() == 3.0f);
    CHECK (gestures.begun == 1);
    // Back to 2.0 (the host's value), the left arrow steps to 1.0.
    space.setValueNotifyingHost (space.convertTo0to1 (2.0f));
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (space.get() == 1.0f);
    // At 0.0, the left arrow stays there with no gesture.
    space.setValueNotifyingHost (space.convertTo0to1 (0.0f));
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (space.get() == 0.0f);
    CHECK (gestures.begun == 2);
    // Between stops, the arrows step to the next stop: up from 1.25, down from 2.25.
    space.setValueNotifyingHost (space.convertTo0to1 (1.25f));
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK (space.get() == 2.0f);
    space.setValueNotifyingHost (space.convertTo0to1 (2.25f));
    CHECK (dots.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK (space.get() == 2.0f);
    // Between stops, the dots read the value, picking the nearest stop.
    space.setValueNotifyingHost (space.convertTo0to1 (2.4f));
    CHECK (dots.chosen() == 2);
    CHECK_THAT (dots.position(), WithinAbs (2.4, 1.0e-4));
    space.setValueNotifyingHost (space.convertTo0to1 (2.6f));
    CHECK (dots.chosen() == 3);

    // A screen reader sets any value between the stops, clamps it, and reads the parameter's text.
    const auto handler = dots.createAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    handler->getValueInterface()->setValue (1.25);
    CHECK_THAT (space.get(), WithinAbs (1.25, 1.0e-4));
    CHECK_THAT (dots.position(), WithinAbs (1.25, 1.0e-4));
    CHECK_THAT (handler->getValueInterface()->getCurrentValue(), WithinAbs (1.25, 1.0e-4));
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "1.25");
    handler->getValueInterface()->setValue (7.0);
    CHECK (space.get() == 3.0f);
    handler->getValueInterface()->setValue (-2.0);
    CHECK (space.get() == 0.0f);
    // A stop name picks its stop; a value's text does nothing.
    handler->getValueInterface()->setValueAsString ("plate");
    CHECK (space.get() == 3.0f);
    handler->getValueInterface()->setValueAsString ("Room");
    CHECK (space.get() == 0.0f);
    handler->getValueInterface()->setValueAsString ("1.50");
    CHECK (space.get() == 0.0f);
    const auto range = handler->getValueInterface()->getRange();
    CHECK (range.getMinimumValue() == 0.0);
    CHECK (range.getMaximumValue() == 3.0);
    CHECK (range.getInterval() == 1.0);

    space.removeListener (&gestures);
}

TEST_CASE ("Stop dots read a point on the line through them, a drag is one gesture each time, and choice dots don't drag")
{
    Editor host;
    struct Gestures final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { (starting ? begun : ended)++; }
        int begun = 0, ended = 0;
    } gestures;
    juce::AudioParameterFloat space (juce::ParameterID { "space", 1 }, "Space", juce::NormalisableRange<float> { 0.0f, 3.0f }, 2.0f,
                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) {
                                         return juce::String (value, 2);
                                     }));
    space.addListener (&gestures);
    staple::WheelDots dots (space, { "Room", "Chamber", "Hall", "Plate" });
    dots.setCentres ({ { 10, 10 }, { 40, 10 }, { 70, 10 }, { 100, 10 } });

    // A point on the line through the dots reads as the value it stands for, past either end included.
    CHECK_THAT (dots.positionAt ({ 17.5f, 10.0f }), WithinAbs (0.25, 1.0e-4));
    CHECK_THAT (dots.positionAt ({ 55.0f, 30.0f }), WithinAbs (1.5, 1.0e-4));
    CHECK_THAT (dots.positionAt ({ 40.0f, 10.0f }), WithinAbs (1.0, 1.0e-4));
    CHECK_THAT (dots.positionAt ({ 130.0f, 10.0f }), WithinAbs (3.0, 1.0e-4));
    CHECK_THAT (dots.positionAt ({ -20.0f, 10.0f }), WithinAbs (0.0, 1.0e-4));

    // A press on the first dot picks it: one gesture, and it lands on the stop.
    dots.mouseDown (harness::mouseEvent (dots, { 10.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier));
    dots.mouseUp (harness::mouseEvent (dots, { 10.0f, 10.0f }));
    CHECK (space.get() == 0.0f);
    CHECK (gestures.begun == 1);
    CHECK (gestures.ended == 1);

    // One press, two moves, one gesture, ending on the last stop.
    dots.mouseDown (harness::mouseEvent (dots, { 10.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier));
    dots.mouseDrag (harness::mouseEvent (dots, { 25.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier, juce::Point<float> { 10.0f, 10.0f }));
    dots.mouseDrag (harness::mouseEvent (dots, { 130.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier, juce::Point<float> { 10.0f, 10.0f }));
    dots.mouseUp (harness::mouseEvent (dots, { 130.0f, 10.0f }));
    CHECK (space.get() == 3.0f);
    CHECK (gestures.begun == 2);
    CHECK (gestures.ended == 2);

    // A press on the last dot makes no gesture, but its drag is one gesture of its own, back to 1.5.
    dots.mouseDown (harness::mouseEvent (dots, { 100.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier));
    dots.mouseDrag (harness::mouseEvent (dots, { 55.0f, 30.0f }, juce::ModifierKeys::leftButtonModifier, juce::Point<float> { 100.0f, 10.0f }));
    dots.mouseUp (harness::mouseEvent (dots, { 55.0f, 30.0f }));
    CHECK_THAT (space.get(), WithinAbs (1.5, 1.0e-4));
    CHECK (gestures.begun == 3);
    CHECK (gestures.ended == 3);

    // A drag that never moved is not a gesture at all.
    dots.mouseDrag (harness::mouseEvent (dots, { 100.0f, 10.0f }, juce::ModifierKeys::leftButtonModifier, juce::Point<float> { 100.0f, 10.0f }));
    dots.mouseUp (harness::mouseEvent (dots, { 100.0f, 10.0f }));
    CHECK_THAT (space.get(), WithinAbs (1.5, 1.0e-4));
    CHECK (gestures.begun == 3);
    CHECK (gestures.ended == 3);

    // Choice dots ignore a drag: the press picks, the drag does nothing, the value is the pick's.
    auto& choiceDots = *host.wheel->choiceDots();
    const auto atZero = choiceDots.centreOf (0);
    const auto mid = choiceDots.centreOf (1) + (choiceDots.centreOf (2) - choiceDots.centreOf (1)) * 0.5f;
    choiceDots.mouseDown (harness::mouseEvent (choiceDots, atZero, juce::ModifierKeys::leftButtonModifier));
    choiceDots.mouseDrag (harness::mouseEvent (choiceDots, mid, juce::ModifierKeys::leftButtonModifier, atZero));
    choiceDots.mouseUp (harness::mouseEvent (choiceDots, mid));
    CHECK (choiceDots.chosen() == 0);
    CHECK (juce::roundToInt (host.value (TestProcessor::placementId)) == 0);

    space.removeListener (&gestures);
}
