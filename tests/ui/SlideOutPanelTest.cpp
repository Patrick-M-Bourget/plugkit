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
#include "plugkit/ui/staple/controls/LabelledKnob.h"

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
    CHECK (panel.hasThreshold());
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

TEST_CASE ("Slide-out drawer accepts two existing dials without a threshold or a corner action")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioParameterFloat a ({ "a", 1 }, "First", { 0.0f, 1.0f }, 0.5f);
    juce::AudioParameterFloat b ({ "b", 1 }, "Second", { 0.0f, 1.0f }, 0.25f);
    staple::LabelledKnob left (a, "First", 40), right (b, "Second", 56);
    for (auto* dial : { &left, &right }) dial->setLook (staple::Knob::Look::refined);
    staple::SlideOutPanel drawer (left, right);
    CHECK_FALSE (drawer.hasThreshold());
    CHECK (drawer.getNumChildComponents() == 2);
    CHECK (&drawer.firstKnob() == &left.knob());
    CHECK (&drawer.secondKnob() == &right.knob());
    CHECK (left.getBottom() == right.getBottom());
    CHECK (drawer.getLocalBounds().contains (left.getBounds()));
    CHECK (drawer.getLocalBounds().contains (right.getBounds()));
    CHECK_FALSE (left.getBounds().intersects (right.getBounds()));
    const auto rightBounds = right.getBounds();
    drawer.setSize (drawer.idealWidth() / 2, drawer.idealHeight());
    CHECK (right.getBounds() == rightBounds);
    drawer.setSize (drawer.idealWidth(), drawer.idealHeight());
    CHECK (right.getBounds() == rightBounds);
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
    CHECK (host.right.getBounds() == juce::Rectangle<int> (89, 27, slideOut::icon, slideOut::icon));
    CHECK (host.left.getBounds() == juce::Rectangle<int> (59, 27, slideOut::icon, slideOut::icon));
    CHECK (host.middle.getBounds() == juce::Rectangle<int> (46, 57, slideOut::columnWidth, slideOut::buttonHeight));
    // The knob in the column right of them, its ring's lane inside the panel and clear of the control's column.
    const auto centre = panel.firstKnob().getBounds().getCentre();
    CHECK (centre == juce::Point<int> (166, 48));
    const float reach = panel.firstKnob().getFaceRadius() + staple::ParameterRing::offset + staple::ParameterRing::lane;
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

    juce::Component readout;
    panel.setLower (&readout);
    CHECK (host.left.getBottom() < host.middle.getY());
    CHECK (host.middle.getBottom() < readout.getY());
    CHECK (readout.getBounds().getCentreX() == host.middle.getBounds().getCentreX());
    CHECK (panel.getLocalBounds().contains (readout.getBounds()));
    CHECK (readout.getExplicitFocusOrder() == 5);
    panel.setKnobs (staple::SlideOutPanel::Knobs::two);
    CHECK_FALSE (readout.isVisible());
    CHECK (panel.firstKnob().getDiameter() == staple::tokens::knob::small);
    CHECK (panel.getWidth() == slideOut::width);
    CHECK (panel.secondKnob().isVisible());
    CHECK (panel.firstKnob().getBounds().getCentre() == juce::Point<int> (65, 74));
    CHECK (panel.secondKnob().getExplicitFocusOrder() == 7);
}

TEST_CASE ("A single switch shares the selector row without squeezing its text or moving into the dials")
{
    Panel host;
    auto& panel = host.panel;
    panel.setIcons (nullptr, &host.right);
    CHECK (host.middle.getWidth() == slideOut::columnWidth);
    CHECK (host.middle.getRight() < host.right.getX());
    CHECK (host.middle.getBounds().getCentreY() == host.right.getBounds().getCentreY());
    CHECK (host.middle.getBottom() < panel.firstKnob().getBounds().getCentreY() - panel.firstKnob().getFaceRadius());
    CHECK (panel.getLocalBounds().contains (host.right.getBounds()));
    panel.setIcons (&host.left, &host.right);
    CHECK (panel.getWidth() == slideOut::width);
}

TEST_CASE ("A threshold fader and a ring use only their own columns when the actions are absent")
{
    Panel host;
    auto& panel = host.panel;
    panel.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    const int fullWidth = panel.getWidth();
    panel.setMiddle (nullptr);
    CHECK (panel.getWidth() == fullWidth);
    panel.setIcons (nullptr, nullptr);
    CHECK (panel.getWidth() == fullWidth - slideOut::columnWidth - slideOut::gap);
    CHECK (panel.getLocalBounds().contains (panel.firstKnob().getBounds()));
    CHECK (panel.firstKnob().getX() >= panel.threshold().getRight());
    panel.setMiddle (&host.middle);
    CHECK (panel.getWidth() == fullWidth);
}

TEST_CASE ("Sync sits at the upper right of the ring without shifting the knob or its focus order")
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

    CHECK (panel.idealHeight() == slideOut::height);
    CHECK (panel.getHeight() == panel.idealHeight());
    CHECK (panel.getWidth() == panel.idealWidth());
    CHECK (panel.firstKnob().getBounds().getCentre() == centreBefore);
    CHECK (panel.getLocalBounds().contains (sync.getBounds()));
    CHECK (sync.getX() > centreBefore.x);
    CHECK (sync.getBottom() < centreBefore.y);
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
    CHECK (panel.firstKnob().getLook() == staple::Knob::Look::refined);
    CHECK (panel.secondKnob().getLook() == staple::Knob::Look::refined);
    CHECK (firstLabel->getBounds().getCentre() == juce::Point<int> (65, 96));
    CHECK (secondLabel->getBounds().getCentre() == juce::Point<int> (105, 96));
    CHECK (firstLabel->getRight() <= secondLabel->getX());
    CHECK (secondLabel->getWidth() == slideOut::columnWidth / 2);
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
    CHECK (host.right.getBounds() == juce::Rectangle<int> (128, 7, 22, 22));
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

TEST_CASE ("Labelled drawers share a single open card, skip disabled dials and keep Hold on Release")
{
    Panel host;
    auto& owner = *host.editor;
    auto& parameter = host.parameter (TestProcessor::mixId);
    staple::LabelledKnob left (parameter, "Attack", 40), right (parameter, "Release", 40);
    for (auto* dial : { &left, &right }) dial->setLook (staple::Knob::Look::refined);
    staple::ParameterRing hold (right.knob(), parameter);
    staple::SlideOutPanel timing (left, right);
    timing.addSecondRing (hold);
    owner.addChildComponent (timing);
    juce::Component anchor;
    owner.addAndMakeVisible (anchor);
    anchor.setBounds (200, 240, 65, 20);
    const juce::Rectangle<int> area { 0, 0, 500, 300 };
    CHECK (host.panel.firstEditableControl() == &host.panel.threshold());
    host.panel.showAsCard (anchor, area);
    timing.showAsCard (anchor, area);
    CHECK_FALSE (host.panel.isCard());
    CHECK (timing.firstEditableControl() == &left.knob());
    left.setEnabled (false);
    CHECK (timing.firstEditableControl() == &right.knob());
    CHECK (hold.getExplicitFocusOrder() > right.getExplicitFocusOrder());
    CHECK (hold.getBounds() == timing.getLocalArea (&right.knob(), right.knob().getLocalBounds()));
    CHECK (right.getBounds().contains (hold.getBounds()));
    CHECK (timing.getLocalArea (&left.knob(), left.knob().getLocalBounds()).getCentreY() == hold.getBounds().getCentreY());
    CHECK_FALSE (left.getBounds().intersects (hold.getBounds()));
    CHECK (timing.keyWhileCard (juce::KeyPress (juce::KeyPress::escapeKey)));
    CHECK_FALSE (timing.isCard());
}

TEST_CASE ("A card with a knob icon opens at standard height, over its control or clamped at the top")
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
    CHECK (panel.getBounds() == juce::Rectangle<int> (216, 182, 208, 108));

    const auto original = sync.getBounds();
    REQUIRE_FALSE (original.isEmpty());
    staple::IconButton replacement ("Other", staple::Icon::note);
    panel.setKnobIcon (&replacement);
    CHECK (sync.getParentComponent() == nullptr);
    CHECK (replacement.getParentComponent() == &panel);
    CHECK (replacement.getBounds() == original);
    CHECK (replacement.getExplicitFocusOrder() == panel.firstKnob().getExplicitFocusOrder() - 1);
    panel.showAsCard (corner, within);
    CHECK (panel.getBounds() == juce::Rectangle<int> (312, 20, 208, 108));

    panel.hideCard();
    host.editor->removeChildComponent (&above);
    host.editor->removeChildComponent (&corner);
    panel.setKnobIcon (nullptr);
}
