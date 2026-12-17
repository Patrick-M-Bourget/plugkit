// The suite's slide-out panel, lifted from eq1's dynamics section (eq1's plugin/DynamicsSection.cpp, eq1 at 9f171ae):
// laid out at eq1's size, its Threshold fader attached to the test processor's Threshold, with its Bypass standing in for
// the automatic step's switch (eq1's Auto Threshold, comp1's Follows Comp).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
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

TEST_CASE ("With one knob and its ring, the slide-out panel hides the second knob and puts the first in a column of its own, wide and tall enough for the ring; two knobs again is eq1's layout")
{
    Panel host;
    auto& panel = host.panel;
    TestProcessor& processor = host.processor;
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    staple::ParameterRing ring (panel.firstKnob(), *processor.parameterState().getParameter (TestProcessor::mixId));
    panel.addRing (ring);

    CHECK (panel.idealWidth() == slideOut::width + slideOut::gap + staple::SlideOutPanel::ringColumn);
    CHECK (panel.getWidth() == panel.idealWidth());
    CHECK (panel.getHeight() == slideOut::height);
    CHECK_FALSE (panel.secondKnob().isVisible());
    // The fader where it was; the icons and the control centred down their column.
    CHECK (panel.threshold().getBounds() == juce::Rectangle<int> (10, 14, slideOut::faderWidth, slideOut::faderTrack));
    CHECK (host.right.getBounds() == juce::Rectangle<int> (102, 29, slideOut::icon, slideOut::icon));
    CHECK (host.left.getBounds() == juce::Rectangle<int> (76, 29, slideOut::icon, slideOut::icon));
    CHECK (host.middle.getBounds() == juce::Rectangle<int> (46, 55, slideOut::columnWidth, slideOut::buttonHeight));
    // The knob in the column right of them, its ring's lane inside the panel and clear of the control's column.
    const auto centre = panel.firstKnob().getBounds().getCentre();
    CHECK (centre == juce::Point<int> (166, 48));
    const float reach = staple::tokens::knob::small / 2.0f + staple::ParameterRing::offset + staple::ParameterRing::lane;
    const auto ringBox = juce::Rectangle<float> (2.0f * reach, 2.0f * reach).withCentre (centre.toFloat());
    CHECK (juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (panel.getWidth()), static_cast<float> (panel.getHeight())).contains (ringBox));
    CHECK (ringBox.getX() >= static_cast<float> (host.middle.getRight()));

    // Tab's order: the fader, the icons, the control, the knob; the hidden knob has none.
    CHECK (panel.threshold().getExplicitFocusOrder() == 1);
    CHECK (host.middle.getExplicitFocusOrder() == 4);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 5);
    CHECK (ring.getExplicitFocusOrder() == 6);
    // The ring stays on the knob, whose bounds take in the ring's lane.
    CHECK (ring.getBounds() == panel.firstKnob().getBounds());
    CHECK (static_cast<float> (panel.firstKnob().getWidth()) >= 2.0f * reach);

    panel.setKnobs (staple::SlideOutPanel::Knobs::two);
    CHECK (panel.getWidth() == slideOut::width);
    CHECK (panel.secondKnob().isVisible());
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (65, 74));
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 7);
}

TEST_CASE ("An icon over the ringed knob sits centred above its ring, grows the panel by its height, and comes before the knob in Tab's order")
{
    Panel host;
    auto& panel = host.panel;
    TestProcessor& processor = host.processor;
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    staple::ParameterRing ring (panel.firstKnob(), *processor.parameterState().getParameter (TestProcessor::mixId));
    panel.addRing (ring);
    const auto centreBefore = panel.firstKnob().getBounds().getCentre();
    staple::IconButton sync ("Sync", staple::Icon::note);
    panel.setKnobIcon (&sync);

    CHECK (panel.idealHeight() == slideOut::height + slideOut::icon + slideOut::iconGap);
    CHECK (panel.getHeight() == panel.idealHeight());
    CHECK (panel.getWidth() == panel.idealWidth());
    // Centred over the knob, above its ring's lane, which keeps its room and stays inside the panel.
    const auto centre = panel.firstKnob().getBounds().getCentre();
    CHECK (sync.getBounds().getCentreX() == centre.x);
    CHECK (centre.y == centreBefore.y + slideOut::icon + slideOut::iconGap);
    const float reach = staple::tokens::knob::small / 2.0f + staple::ParameterRing::offset + staple::ParameterRing::lane;
    CHECK (static_cast<float> (sync.getBottom()) <= static_cast<float> (centre.y) - reach);
    CHECK (sync.getY() >= slideOut::paddingY);
    CHECK (static_cast<float> (centre.y) + reach <= static_cast<float> (panel.getHeight()));
    CHECK (sync.getExplicitFocusOrder() == panel.firstKnob().getExplicitFocusOrder() - 1);

    // Taken away, the panel is as it was.
    panel.setKnobIcon (nullptr);
    CHECK (panel.getHeight() == slideOut::height);
    CHECK (panel.firstKnob().getBounds().getCentre() == centreBefore);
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

TEST_CASE ("Slide-out Threshold text reads the automatic step by name or Auto, caps dB at the range's top, and a double-click returns the top step")
{
    Panel host;
    auto& fader = host.panel.threshold();
    CHECK (fader.getDoubleClickReturnValue() == 0.0);
    fader.setAuto ("Follows Comp", "F");
    CHECK (fader.getDoubleClickReturnValue() == fader.autoPosition());

    CHECK (fader.getValueFromText ("follows comp") == fader.autoPosition());
    CHECK (fader.getValueFromText (" AUTO ") == fader.autoPosition());
    CHECK (fader.getValueFromText ("-12.5 dB") == -12.5);
    CHECK (fader.getValueFromText ("+6 dB") == 0.0); // capped at the range's top, not the automatic step

    CHECK (fader.getTextFromValue (-12.5) == plugkit::ui::valueText::signedDb (-12.5));
    CHECK_FALSE (fader.isAuto (0.05));
    CHECK (fader.isAuto (0.1));
}

TEST_CASE ("Slide-out Threshold set outside a drag is one undo step on both its parameters, and keeps Threshold while automatic")
{
    Panel host;
    auto& fader = host.panel.threshold();
    fader.setAuto ("Follows Comp", "F");
    staple::ThresholdAttachment attachment (fader, host.parameter (TestProcessor::thresholdId), &host.parameter (TestProcessor::bypassId),
                                            &host.processor.editHistory());
    auto& history = host.processor.editHistory();
    const int before = history.undoSteps();

    fader.setValue (fader.autoPosition(), juce::sendNotificationSync);
    CHECK (host.value (TestProcessor::bypassId) == 1.0f);
    CHECK (host.value (TestProcessor::thresholdId) == -40.0f); // kept for when the fader comes back down
    CHECK (history.undoSteps() == before + 1);

    fader.setValue (-30.0, juce::sendNotificationSync);
    CHECK (host.value (TestProcessor::bypassId) == 0.0f);
    CHECK (host.value (TestProcessor::thresholdId) == -30.0f);
    CHECK (history.undoSteps() == before + 2);

    history.undo();
    CHECK (host.value (TestProcessor::bypassId) == 1.0f);
    CHECK (host.value (TestProcessor::thresholdId) == -40.0f);
    CHECK (fader.getValue() == fader.autoPosition());

    history.undo();
    CHECK (host.value (TestProcessor::bypassId) == 0.0f);
    CHECK_THAT (fader.getValue(), Catch::Matchers::WithinAbs (-40.0, 1.0e-9));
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

TEST_CASE ("A choice in the slide-out panel's middle row is a ChoiceChip under the icons, across the column, in Tab's order after them")
{
    // delay1's Key (Input or Sidechain) under its Gate's on switch, as eq1's dynamics section keeps its own detection
    // choices in the panel.
    Panel host;
    auto& parameter = *host.processor.parameterState().getParameter (TestProcessor::placementId);
    staple::ChoiceChip chip { parameter, host.processor.editHistory(), {} };
    host.panel.setMiddle (&chip);
    CHECK (chip.getParentComponent() == &host.panel);
    CHECK_FALSE (host.middle.isShowing());
    CHECK (chip.getBounds() == juce::Rectangle<int> (46, 31, slideOut::columnWidth, slideOut::buttonHeight));
    CHECK (chip.getY() >= host.right.getBottom());
    CHECK (chip.getExplicitFocusOrder() == host.right.getExplicitFocusOrder() + 1);
    CHECK (chip.getTitle() == parameter.getName (100));
    host.panel.setMiddle (nullptr);
}

TEST_CASE ("As a card the slide-out panel floats its gap over a control, moves when shown again, stays inside its area, is as wide as its knobs make it, and comes to the front")
{
    Panel host;
    auto& panel = host.panel;
    const juce::Rectangle<int> within { 20, 20, 500, 400 };
    juce::Component above;
    host.editor->addAndMakeVisible (above);
    above.setBounds (300, 300, 40, 40);
    juce::Component cover;
    host.editor->addAndMakeVisible (cover);
    cover.setBounds (0, 0, 0, 0);

    panel.showAsCard (above, within);
    CHECK (panel.isCard());
    CHECK (panel.isVisible());
    CHECK (panel.getBounds() == juce::Rectangle<int> (253, 182, 134, 108));
    CHECK (host.editor->getIndexOfChildComponent (&panel) > host.editor->getIndexOfChildComponent (&cover));

    int closed = 0;
    panel.onCardClosed = [&closed] { ++closed; };
    juce::Component other;
    host.editor->addAndMakeVisible (other);
    other.setBounds (100, 200, 40, 40);
    panel.showAsCard (other, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (53, 82, 134, 108));
    CHECK (panel.isCard());
    CHECK (closed == 0);

    juce::Component corner;
    host.editor->addAndMakeVisible (corner);
    corner.setBounds (500, 40, 40, 40);
    panel.showAsCard (corner, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (386, 20, 134, 108));

    panel.hideCard();
    CHECK (closed == 1);
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    panel.showAsCard (above, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (216, 182, 208, 108));
    CHECK (panel.getWidth() == panel.idealWidth());

    host.editor->removeChildComponent (&above);
    host.editor->removeChildComponent (&other);
    host.editor->removeChildComponent (&corner);
    host.editor->removeChildComponent (&cover);
}

TEST_CASE ("A card closes once and says so: hideCard on a panel that isn't a card does nothing, only Escape of the keys closes it, and a card taken out of its window closes")
{
    Panel host;
    auto& panel = host.panel;
    const juce::Rectangle<int> within { 20, 20, 500, 400 };
    juce::Component above;
    host.editor->addAndMakeVisible (above);
    above.setBounds (300, 300, 40, 40);

    int closed = 0;
    panel.onCardClosed = [&closed] { ++closed; };
    panel.hideCard();
    CHECK (closed == 0);
    CHECK (panel.isVisible());
    CHECK_FALSE (panel.isCard());

    panel.showAsCard (above, within);
    CHECK (panel.isCard());
    CHECK_FALSE (panel.keyWhileCard (juce::KeyPress ('a')));
    CHECK_FALSE (panel.keyWhileCard (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (panel.isCard());
    CHECK (closed == 0);

    CHECK (panel.keyWhileCard (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK (closed == 1);
    CHECK_FALSE (panel.isCard());
    CHECK_FALSE (panel.isVisible());
    CHECK_FALSE (panel.keyWhileCard (juce::KeyPress (juce::KeyPress::escapeKey)));
    panel.hideCard();
    CHECK (closed == 1);

    panel.showAsCard (above, within);
    panel.hideCard();
    CHECK (closed == 2);
    CHECK_FALSE (panel.isVisible());

    panel.showAsCard (above, within);
    host.editor->removeChildComponent (&panel);
    CHECK_FALSE (panel.isCard());
    CHECK (closed == 3);

    host.editor->removeChildComponent (&above);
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

TEST_CASE ("A knob icon leaves the two-knob layout's height, grows the panel again with the ring layout, keeps the column centred, and a second icon replaces the first")
{
    Panel host;
    auto& panel = host.panel;
    staple::IconButton sync ("Sync", staple::Icon::note);

    panel.setKnobIcon (&sync);
    CHECK (panel.idealHeight() == slideOut::height);
    CHECK (panel.getHeight() == slideOut::height);
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (65, 74));
    CHECK (panel.secondKnob().getBounds().getCentre() == juce::Point<int> (105, 74));

    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    CHECK (panel.getWidth() == slideOut::width + slideOut::gap + staple::SlideOutPanel::ringColumn);
    CHECK (panel.getHeight() == slideOut::height + slideOut::icon + slideOut::iconGap);
    CHECK (sync.getBounds() == juce::Rectangle<int> (155, 6, 22, 22));
    CHECK (host.right.getBounds() == juce::Rectangle<int> (102, 42, 22, 22));
    CHECK (host.left.getBounds() == juce::Rectangle<int> (76, 42, 22, 22));
    CHECK (host.middle.getBounds() == juce::Rectangle<int> (46, 68, 78, 24));
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (166, 74));
    CHECK (host.left.getExplicitFocusOrder() == 2);
    CHECK (host.right.getExplicitFocusOrder() == 3);
    CHECK (host.middle.getExplicitFocusOrder() == 4);
    CHECK (sync.getExplicitFocusOrder() == 5);
    CHECK (panel.firstKnob().getExplicitFocusOrder() == 6);

    panel.setKnobs (staple::SlideOutPanel::Knobs::two);
    CHECK (panel.getHeight() == slideOut::height);
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    CHECK (panel.getHeight() == slideOut::height + slideOut::icon + slideOut::iconGap);

    staple::IconButton other ("Other", staple::Icon::note);
    panel.setKnobIcon (&other);
    CHECK (sync.getParentComponent() == nullptr);
    CHECK (other.getParentComponent() == &panel);
    CHECK (other.getBounds() == juce::Rectangle<int> (155, 6, 22, 22));
    CHECK (other.getExplicitFocusOrder() == 5);

    panel.setKnobIcon (nullptr);
}

TEST_CASE ("A card with a knob icon opens at the taller height, over its control or clamped at the top")
{
    Panel host;
    auto& panel = host.panel;
    staple::IconButton sync ("Sync", staple::Icon::note);
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    panel.setKnobIcon (&sync);
    const juce::Rectangle<int> within { 20, 20, 500, 400 };
    juce::Component above;
    host.editor->addAndMakeVisible (above);
    above.setBounds (300, 300, 40, 40);
    juce::Component corner;
    host.editor->addAndMakeVisible (corner);
    corner.setBounds (500, 40, 40, 40);

    panel.showAsCard (above, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (216, 156, 208, 134));

    panel.showAsCard (corner, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (312, 20, 208, 134));

    panel.hideCard();
    host.editor->removeChildComponent (&above);
    host.editor->removeChildComponent (&corner);
    panel.setKnobIcon (nullptr);
}
