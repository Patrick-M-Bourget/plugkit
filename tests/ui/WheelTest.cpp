// The Wheel (plugkit#345), a strip's centre knob as Pro-R 2's Space wheel, against plugkit's test editor
// (TestProcessor.h): its Gain stands in for the wheel's parameter (reverb1's Decay), Mix for the satellite's (Size) and
// Stereo Placement for the choice dots' (Space).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"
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
    dots->mouseDown (harness::mouseEvent (*dots, dots->centreOf (3)));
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
