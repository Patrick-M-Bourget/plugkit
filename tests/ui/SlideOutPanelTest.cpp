// The suite's slide-out panel, lifted from eq1's dynamics section (eq1's plugin/DynamicsSection.cpp, eq1 at 9f171ae):
// laid out at eq1's size, its Threshold fader attached to the test processor's Threshold, with its Bypass standing in for
// the automatic step's switch (eq1's Auto Threshold, comp1's Follows Comp).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/SlideOutPanel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>

using plugkit::test::TestProcessor;

namespace
{
namespace slideOut = staple::tokens::slideOut;

struct Panel : harness::OpenEditor<TestProcessor>
{
    Panel()
    {
        editor->addAndMakeVisible (panel);
        panel.setTopLeftPosition (10, 10);
        panel.setIcons (&left, &right);
        panel.setMiddle (&middle);
    }
    ~Panel() { editor->removeChildComponent (&panel); }

    staple::SlideOutPanel panel { -80.0, 0.0, "Attack", "A", "Release", "R" };
    staple::IconButton left { "Detection Source", staple::Icon::detectionSource }, right { "Detection Audition", staple::Icon::headphones };
    juce::TextButton middle { "Range" };
};
} // namespace

TEST_CASE ("The slide-out panel is laid out as eq1's dynamics section: the fader at its left, the icons, the control and two small knobs in a column")
{
    Panel host;
    auto& panel = host.panel;
    CHECK (panel.getWidth() == slideOut::width);
    CHECK (panel.getHeight() == slideOut::height);
    CHECK (panel.threshold().getBounds() == juce::Rectangle<int> (10, 14, slideOut::faderWidth, slideOut::faderTrack));
    CHECK (host.right.getBounds() == juce::Rectangle<int> (102, 6, slideOut::icon, slideOut::icon));
    CHECK (host.left.getBounds() == juce::Rectangle<int> (76, 6, slideOut::icon, slideOut::icon));
    CHECK (host.middle.getBounds() == juce::Rectangle<int> (46, 31, slideOut::columnWidth, slideOut::buttonHeight));
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (65, 74));
    CHECK (panel.secondKnob().getBounds().getCentre() == juce::Point<int> (105, 74));
    CHECK (panel.firstKnob().getName() == "Attack");

    // Tab's order: the fader, then the column top to bottom, left to right.
    CHECK (panel.threshold().getExplicitFocusOrder() == 1);
    CHECK (host.left.getExplicitFocusOrder() == 2);
    CHECK (host.right.getExplicitFocusOrder() == 3);
    CHECK (host.middle.getExplicitFocusOrder() == 4);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 5);
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 6);
}

TEST_CASE ("The Threshold fader stores Threshold, steps to its automatic step above the range's top, and reads it by name")
{
    Panel host;
    auto& fader = host.panel.threshold();
    fader.setAuto ("Follows Comp", "F");
    staple::ThresholdAttachment attachment (fader, host.parameter (TestProcessor::thresholdId), &host.parameter (TestProcessor::bypassId),
                                            &host.processor.editHistory());
    CHECK (fader.getValue() == -40.0);
    CHECK (fader.getMaximum() == fader.autoPosition());

    fader.setValue (-20.0, juce::sendNotificationSync);
    CHECK (host.value (TestProcessor::thresholdId) == -20.0f);
    CHECK (host.value (TestProcessor::bypassId) == 0.0f);

    // A step up from the range's top is the automatic step; a step down from it the top.
    CHECK (fader.landStep (0.0, 0.1) == fader.autoPosition());
    CHECK (fader.landStep (fader.autoPosition(), 2.9) == 0.0);
    fader.setValue (fader.autoPosition(), juce::sendNotificationSync);
    CHECK (host.value (TestProcessor::bypassId) == 1.0f);
    CHECK (host.value (TestProcessor::thresholdId) == -20.0f); // kept for when it comes back down
    CHECK (fader.getTextFromValue (fader.getValue()) == "Follows Comp");

    // The switch turned off elsewhere shows Threshold again.
    host.set (TestProcessor::bypassId, 0.0f);
    CHECK_THAT (fader.getValue(), Catch::Matchers::WithinAbs (-20.0, 1.0e-9));
}

TEST_CASE ("The Threshold fader without an automatic step tops out at the range's top, and fills its track to the level it reads")
{
    Panel host;
    auto& fader = host.panel.threshold();
    CHECK_FALSE (fader.hasAuto());
    CHECK (fader.getMaximum() == 0.0);
    CHECK_FALSE (fader.isAuto (2.0));

    double level = -30.0;
    fader.readLevel = [&level] { return level; };
    host.fixTickSeconds (1.0 / 60.0);
    host.settleUntil ([&] { return fader.levelShown() > -30.5; });
    CHECK (fader.levelShown() == -30.0);
    CHECK (fader.levelTopY (-30.0) == fader.thumbCentreY (-30.0));
    // Above the top it stops at the top.
    CHECK (fader.levelTopY (6.0) == fader.thumbCentreY (0.0));
    fader.resetLevel();
    CHECK (fader.levelShown() == plugkit::levelFloorDb);
}

TEST_CASE ("Slide-out panel slots take the caller's icons and control, empty or swap them, keep Tab's order without gaps, and label the knobs")
{
    Panel host;
    auto& panel = host.panel;

    auto* firstLabel = dynamic_cast<juce::Label*> (panel.firstKnob().getLabel());
    REQUIRE (firstLabel != nullptr);
    auto* secondLabel = dynamic_cast<juce::Label*> (panel.secondKnob().getLabel());
    REQUIRE (secondLabel != nullptr);
    CHECK (firstLabel->getText() == "A");
    CHECK (secondLabel->getText() == "R");
    CHECK (firstLabel->getBounds() == juce::Rectangle<int> (50, 90, 30, 12));
    CHECK (secondLabel->getBounds() == juce::Rectangle<int> (90, 90, 30, 12));
    CHECK_FALSE (firstLabel->isAccessible());
    CHECK_FALSE (secondLabel->isAccessible());
    bool clicks = true, childClicks = true;
    firstLabel->getInterceptsMouseClicks (clicks, childClicks);
    CHECK_FALSE (clicks);
    CHECK_FALSE (childClicks);
    bool secondClicks = true, secondChildClicks = true;
    secondLabel->getInterceptsMouseClicks (secondClicks, secondChildClicks);
    CHECK_FALSE (secondClicks);
    CHECK_FALSE (secondChildClicks);

    panel.setAccentColour (juce::Colours::orange);
    CHECK (panel.firstKnob().getArcColour() == juce::Colours::orange);
    CHECK (panel.secondKnob().getArcColour() == juce::Colours::orange);

    panel.setIcons (nullptr, &host.right);
    CHECK (host.left.getParentComponent() == nullptr);
    CHECK (host.right.getParentComponent() == &panel);
    CHECK (host.right.getBounds() == juce::Rectangle<int> (102, 6, 22, 22));
    CHECK (panel.threshold().getExplicitFocusOrder() == 1);
    CHECK (host.right.getExplicitFocusOrder() == 2);
    CHECK (host.middle.getExplicitFocusOrder() == 3);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 4);
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 5);

    panel.setIcons (&host.right, &host.left);
    CHECK (host.right.getParentComponent() == &panel);
    CHECK (host.left.getParentComponent() == &panel);
    CHECK (host.right.getBounds() == juce::Rectangle<int> (76, 6, 22, 22));
    CHECK (host.left.getBounds() == juce::Rectangle<int> (102, 6, 22, 22));
    CHECK (panel.threshold().getExplicitFocusOrder() == 1);
    CHECK (host.right.getExplicitFocusOrder() == 2);
    CHECK (host.left.getExplicitFocusOrder() == 3);
    CHECK (host.middle.getExplicitFocusOrder() == 4);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 5);
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 6);

    panel.setMiddle (nullptr);
    CHECK (host.middle.getParentComponent() == nullptr);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 4);
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 5);
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (65, 74));
}
