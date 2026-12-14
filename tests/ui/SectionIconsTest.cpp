// A section's icons (plugkit#346), eq1's X, power and » over a dynamic Band's Gain, and the slide-out panel opened as a
// card over the knob, against plugkit's test editor (TestProcessor.h): Gain away from 0 dB stands in for a section that
// does something (reverb1's Duck above 0), Phase Invert for its bypass.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/SectionIcons.h"
#include "plugkit/ui/staple/controls/SlideOutPanel.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>

using plugkit::test::TestProcessor;

namespace
{
namespace slideOut = staple::tokens::slideOut;

// The icons over a small knob near the editor's bottom, the panel as a card in a layer over the editor.
struct Section : harness::OpenEditor<TestProcessor>
{
    juce::Component layer;
    staple::Knob knob { staple::tokens::knob::small, "Mix" };
    staple::SectionIcons icons { "Duck & Gate" };
    staple::SlideOutPanel panel { -80.0, 0.0, "Release", "R", "Hold", "H" };
    juce::Rectangle<int> within;

    explicit Section (int knobX = 400)
    {
        editor->addAndMakeVisible (layer);
        layer.setBounds (editor->getLocalBounds());
        layer.setInterceptsMouseClicks (false, true);
        within = layer.getLocalBounds().reduced (12);
        layer.addAndMakeVisible (knob);
        knob.setBounds (knobX, 600, knob.getIdealSize(), knob.getIdealSize());
        layer.addAndMakeVisible (icons);
        icons.setBounds (knob.getBounds().getCentreX() - staple::SectionIcons::idealWidth() / 2, 600 - staple::SectionIcons::height - 4,
                         staple::SectionIcons::idealWidth(), staple::SectionIcons::height);
        layer.addChildComponent (panel);
        icons.isOn = [this] { return std::abs (value (TestProcessor::gainId)) > 0.01f; };
        icons.onClear = [this] { set (TestProcessor::gainId, 0.0f); };
        icons.attachBypass (parameter (TestProcessor::invertId));
        icons.setCard (panel, icons, [this] { return within; });
        icons.refresh();
        settle();
    }

    ~Section()
    {
        layer.removeAllChildren();
        editor->removeChildComponent (&layer);
    }

    void outsideClick (juce::Component& on, juce::Point<float> at)
    {
        panel.pressWhileCard (harness::mouseEvent (on, at));
    }
    // A click on one of the row's buttons, as its press and release make it (a toggle flips, then its listeners hear).
    static void click (juce::Button& button)
    {
        if (button.getClickingTogglesState())
            button.setToggleState (! button.getToggleState(), juce::sendNotificationSync);
        else
            button.onClick();
    }

    bool escape() { return panel.keyWhileCard (juce::KeyPress (juce::KeyPress::escapeKey)); }
};
} // namespace

TEST_CASE ("A section's icons show only while it does something, in a row of X, power and open, titled for the section")
{
    Section host;
    auto& icons = host.icons;
    CHECK_FALSE (icons.isVisible());
    host.set (TestProcessor::gainId, 6.0f);
    host.settle (300);
    CHECK (icons.isVisible());
    CHECK (icons.clearButton().getTitle() == "Clear Duck & Gate");
    CHECK (icons.powerButton().getTitle() == "Duck & Gate Bypass");
    CHECK (icons.openButton().getTitle() == "Show Duck & Gate");
    CHECK (staple::helpAt (&icons.clearButton()).title == "Clear Duck & Gate");
    // X, power, », as they read, each an icon's side with the gap between.
    const int icon = staple::tokens::sectionIcons::icon, gap = staple::tokens::sectionIcons::gap;
    CHECK (icons.clearButton().getBounds() == juce::Rectangle<int> (0, 0, icon, icon));
    CHECK (icons.powerButton().getX() == icon + gap);
    CHECK (icons.openButton().getRight() == icons.getWidth());
    CHECK (icons.clearButton().getExplicitFocusOrder() < icons.powerButton().getExplicitFocusOrder());
    CHECK (icons.powerButton().getExplicitFocusOrder() < icons.openButton().getExplicitFocusOrder());
    host.set (TestProcessor::gainId, 0.0f);
    host.settle (300);
    CHECK_FALSE (icons.isVisible());
}

TEST_CASE ("A section's power bypasses it and its X clears it, which closes the card and hides the row")
{
    Section host;
    auto& icons = host.icons;
    host.set (TestProcessor::gainId, 6.0f);
    host.settle (300);
    Section::click (icons.powerButton());
    host.settle();
    CHECK (host.value (TestProcessor::invertId) > 0.5f);
    CHECK (icons.powerButton().isOff());
    Section::click (icons.powerButton());
    host.settle();
    CHECK (host.value (TestProcessor::invertId) < 0.5f);

    Section::click (icons.openButton());
    host.settle();
    REQUIRE (host.panel.isCard());
    Section::click (icons.clearButton());
    host.settle (300);
    CHECK (std::abs (host.value (TestProcessor::gainId)) < 0.01f);
    CHECK_FALSE (icons.isOpen());
    CHECK_FALSE (host.panel.isVisible());
    CHECK_FALSE (icons.isVisible());
}

TEST_CASE ("The open icon opens the panel as a card just above the knob and closes it again; Escape and a click outside close it too")
{
    Section host;
    auto& icons = host.icons;
    auto& panel = host.panel;
    bool reported = false;
    icons.onOpenChange = [&reported] (bool open) { reported = open; };
    host.set (TestProcessor::gainId, 6.0f);
    host.settle (300);
    Section::click (icons.openButton());
    host.settle();
    CHECK (icons.isOpen());
    CHECK (reported);
    CHECK (icons.openButton().getTitle() == "Hide Duck & Gate");
    REQUIRE (panel.isCard());
    CHECK (panel.isVisible());
    CHECK (panel.getWidth() == panel.idealWidth());
    CHECK (panel.getHeight() == slideOut::height);
    CHECK (panel.getBottom() == icons.getY() - slideOut::cardGap);
    CHECK (panel.getBounds().getCentreX() == host.knob.getBounds().getCentreX());
    // While open the row stays, even with the section doing nothing.
    host.set (TestProcessor::gainId, 0.0f);
    host.settle (300);
    CHECK (icons.isVisible());
    host.set (TestProcessor::gainId, 6.0f);

    // » again closes it.
    Section::click (icons.openButton());
    host.settle();
    CHECK_FALSE (icons.isOpen());
    CHECK_FALSE (reported);
    CHECK_FALSE (panel.isVisible());
    CHECK_FALSE (panel.isCard());

    // Escape.
    Section::click (icons.openButton());
    host.settle();
    REQUIRE (panel.isCard());
    CHECK (host.escape());
    CHECK_FALSE (panel.isCard());
    CHECK_FALSE (icons.isOpen());
    CHECK_FALSE (host.escape());

    // A press inside the card, or on the row (» toggles it itself), leaves it; one outside it closes it.
    Section::click (icons.openButton());
    host.settle();
    REQUIRE (panel.isCard());
    host.outsideClick (panel.threshold(), { 4.0f, 4.0f });
    CHECK (panel.isCard());
    host.outsideClick (icons.openButton(), { 4.0f, 4.0f });
    CHECK (panel.isCard());
    host.outsideClick (icons.powerButton(), { 4.0f, 4.0f });
    CHECK (panel.isCard());
    host.outsideClick (*host.editor, { 20.0f, 20.0f });
    CHECK_FALSE (panel.isCard());
    CHECK_FALSE (icons.isOpen());
}

TEST_CASE ("The card stays inside its area: a knob near the window's edge gets the card clamped beside it")
{
    Section host (4);
    host.set (TestProcessor::gainId, 6.0f);
    host.settle (300);
    Section::click (host.icons.openButton());
    host.settle();
    REQUIRE (host.panel.isCard());
    CHECK (host.within.contains (host.panel.getBounds()));
    CHECK (host.panel.getX() == host.within.getX());
    CHECK (host.panel.getBottom() == host.icons.getY() - slideOut::cardGap);
}

// Renders the row over its knob with the card open, for checking by hand (harness::writeSnapshot): section-card, at 2x.
TEST_CASE ("Section icons snapshot: the row and its card open", "[.screens]")
{
    Section host;
    host.set (TestProcessor::gainId, 6.0f);
    host.settle (300);
    Section::click (host.icons.openButton());
    host.settleAnimations (300);
    const auto area = host.panel.getBounds().getUnion (host.knob.getBounds()).getUnion (host.icons.getBounds()).expanded (24);
    harness::writeSnapshot (*host.editor, "section-card", area);
}
