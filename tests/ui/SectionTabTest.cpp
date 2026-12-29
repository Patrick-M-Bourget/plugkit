// The refined look's section tab and view selector (staple::SectionTab, staple::ViewSelector), against plugkit's test
// editor (TestProcessor.h): Phase Invert stands in for a toggle tab's parameter (reverb1's Sync), Bypass for a section's
// bypass (Duck & Gate's).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Icons.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/ViewSelector.h"

#include <catch2/catch_test_macros.hpp>

using plugkit::test::TestProcessor;
namespace colour = staple::tokens::colour;

TEST_CASE ("A toggle tab turns its bool parameter on and off and lights while on")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SectionTab sync ("Sync");
    sync.setIcon (staple::Icon::note);
    sync.setToggle (host.parameter (TestProcessor::invertId));
    host.editor->addAndMakeVisible (sync);
    sync.setBounds (20, 20, sync.idealWidth(), staple::SectionTab::idealHeight());
    host.settle();
    CHECK (sync.idealWidth() == static_cast<int> (staple::tokens::tab::iconOnly));
    CHECK (sync.openButton() == nullptr);
    CHECK_FALSE (sync.isLit());
    sync.face().setToggleState (true, juce::sendNotification); // a click, as the face toggles
    host.settle();
    CHECK (host.parameter (TestProcessor::invertId).getValue() > 0.5f);
    CHECK (sync.isLit());
    host.set (TestProcessor::invertId, 0.0f);
    host.settle();
    CHECK_FALSE (sync.face().getToggleState());
    CHECK_FALSE (sync.isLit());
    host.editor->removeChildComponent (&sync);
}

TEST_CASE ("A section tab's face and open button open and close it, its power is the section's bypass, and isOn lights it")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SectionTab section ("Duck & Gate");
    section.setPower (host.parameter (TestProcessor::bypassId));
    int opens = 0, closes = 0;
    section.setOpener ([&] (bool open) { ++(open ? opens : closes); });
    bool on = false;
    section.isOn = [&on] { return on; };
    host.editor->addAndMakeVisible (section);
    section.setBounds (20, 20, section.idealWidth(), staple::SectionTab::idealHeight());
    host.settle();
    REQUIRE (section.powerButton() != nullptr);
    REQUIRE (section.openButton() != nullptr);
    CHECK (section.idealWidth() > 2 * static_cast<int> (staple::tokens::tab::sideIcon));
    CHECK (section.openButton()->getTitle() == "Show Duck & Gate");
    CHECK (section.openButton()->getIcon() == staple::Icon::dropdown);
    CHECK_FALSE (section.isLit());
    on = true;
    CHECK (section.isLit());
    on = false;
    section.face().onClick();
    host.settle();
    CHECK (section.isOpen());
    CHECK (opens == 1);
    CHECK (section.isLit());
    CHECK (section.openButton()->getTitle() == "Hide Duck & Gate");
    CHECK (section.openButton()->getIcon() == staple::Icon::dropdown);
    section.openButton()->onClick();
    host.settle();
    CHECK_FALSE (section.isOpen());
    CHECK (closes == 1);
    section.powerButton()->setToggleState (true, juce::sendNotification);
    host.settle();
    CHECK (host.parameter (TestProcessor::bypassId).getValue() > 0.5f);
    CHECK (section.powerButton()->isOff());
    on = true;
    CHECK_FALSE (section.isActive());
    section.face().onClick();
    CHECK (section.isOpen());
    CHECK_FALSE (section.isActive());
    section.openButton()->onClick();
    CHECK_FALSE (section.isOpen());
    section.powerButton()->setToggleState (false, juce::sendNotificationSync);
    CHECK (section.isActive());
    CHECK_FALSE (section.isOpen());
    // Power, the face, then », as they read.
    CHECK (section.powerButton()->getExplicitFocusOrder() < section.face().getExplicitFocusOrder());
    CHECK (section.face().getExplicitFocusOrder() < section.openButton()->getExplicitFocusOrder());
    host.editor->removeChildComponent (&section);
}

TEST_CASE ("A view selector shows its current choice, picks from its choices, and reads as a combo box")
{
    harness::OpenEditor<TestProcessor> host;
    staple::ViewSelector selector;
    host.editor->addAndMakeVisible (selector); // a screen reader reaches only what shows
    selector.setChoices ({ "Tail", "Room", "Field", "Frequency" });
    selector.setBounds (20, 20, static_cast<int> (staple::tokens::tab::selectorWidth), static_cast<int> (staple::tokens::tab::selectorHeight));
    host.settle();
    CHECK (selector.currentName() == "Tail");
    int changed = -1;
    selector.onChange = [&changed] (int index) { changed = index; };
    selector.setCurrent (2);
    CHECK (selector.currentName() == "Field");
    CHECK (changed == -1); // setCurrent is quiet
    selector.pick (3);
    CHECK (changed == 3);
    CHECK (selector.getCurrent() == 3);
    changed = -1;
    selector.pick (3);
    CHECK (changed == -1); // no change, no call
    selector.pick (9);
    CHECK (selector.getCurrent() == 3);
    auto* handler = selector.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::comboBox);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "Frequency");
    host.editor->removeChildComponent (&selector);
}

TEST_CASE ("The view selector is clear at rest and fills while hovered")
{
    staple::ViewSelector selector;
    selector.setChoices ({ "Tail", "Room" });
    selector.setSize (132, 30);
    const auto render = [&selector] (bool hovered) {
        return harness::paintImage (132, 30, [&] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            selector.paintButton (g, hovered, false);
        });
    };
    const auto rest = render (false);
    const auto hover = render (true);
    // A corner of the box, clear of the text, chevron and underline.
    CHECK (rest.getPixelAt (8, 8) == colour::bg0.withAlpha (1.0f));
    CHECK (hover.getPixelAt (8, 8).getBrightness() > rest.getPixelAt (8, 8).getBrightness());
}

// Renders the section tabs and the view selector for checking by hand (harness::writeSnapshot): section-tabs, a Sync
// tab off and on, a Duck & Gate tab closed and open, and the view selector at rest and hovered, at 2x.
TEST_CASE ("Section tab snapshots: toggle and section tabs, and the view selector", "[.screens]")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SectionTab syncOff ("Sync"), syncOn ("Sync"), closed ("Duck & Gate"), open ("Duck & Gate");
    syncOff.setIcon (staple::Icon::note);
    syncOn.setIcon (staple::Icon::note);
    syncOn.face().setToggleState (true, juce::dontSendNotification);
    for (auto* s : { &closed, &open })
    {
        s->setPower (host.parameter (TestProcessor::bypassId));
        s->setOpener ([] (bool) {});
    }
    open.setOpen (true);
    staple::ViewSelector rest, hovered;
    for (auto* v : { &rest, &hovered })
    {
        v->setChoices ({ "Tail", "Room", "Field", "Frequency" });
        v->setSize (132, 30);
    }
    juce::Component row;
    row.setSize (720, 44);
    int x = 10;
    for (auto* s : { &syncOff, &syncOn, &closed, &open })
    {
        row.addAndMakeVisible (*s);
        s->setBounds (x, 10, s->idealWidth(), staple::SectionTab::idealHeight());
        x += s->idealWidth() + 16;
    }
    host.editor->addAndMakeVisible (row);
    host.settle (100);
    const auto image = harness::paintImage ((x + 320) * 2, 120, [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        row.paintEntireComponent (g, false);
        g.addTransform (juce::AffineTransform::translation (10.0f + static_cast<float> (x), 7.0f));
        rest.paintButton (g, false, false);
        g.addTransform (juce::AffineTransform::translation (150.0f, 0.0f));
        hovered.paintButton (g, true, false);
    });
    harness::writeSnapshot (image, "section-tabs");
    host.editor->removeChildComponent (&row);
}

TEST_CASE ("A section tab with a card shows it as it opens and hides it as it closes; the card closing closes the tab")
{
    harness::OpenEditor<TestProcessor> host;
    staple::SectionTab section ("Duck & Gate");
    staple::SlideOutPanel panel (-60.0f, 0.0f, "Release", "Release", "Unused", "");
    bool lastOpen = false;
    section.setOpener ([&lastOpen] (bool open) { lastOpen = open; });
    host.editor->addAndMakeVisible (section);
    host.editor->addChildComponent (panel);
    section.setBounds (300, 400, section.idealWidth(), staple::SectionTab::idealHeight());
    section.setCard (panel, section, [&host] { return host.editor->getLocalBounds().reduced (10); });
    host.settle();
    section.setOpen (true);
    host.settle();
    CHECK (panel.isCard());
    CHECK (panel.isVisible());
    CHECK (lastOpen);
    panel.hideCard();
    host.settle();
    CHECK_FALSE (section.isOpen());
    CHECK_FALSE (lastOpen);
    host.editor->removeChildComponent (&section);
    host.editor->removeChildComponent (&panel);
}

TEST_CASE ("A view selector attached to a choice parameter lists its choices, follows the host and sets it on a pick")
{
    harness::OpenEditor<TestProcessor> host;
    auto& placement = dynamic_cast<juce::AudioParameterChoice&> (host.parameter (TestProcessor::placementId));
    staple::ViewSelector selector ("Placement");
    CHECK_FALSE (selector.isAttached());
    selector.attach (placement);
    CHECK (selector.isAttached());
    CHECK (selector.getChoices() == placement.choices);
    CHECK (selector.getCurrent() == placement.getIndex());
    // The host moves it: the selector follows.
    host.set (TestProcessor::placementId, 2.0f);
    host.settle();
    CHECK (selector.getCurrent() == 2);
    // A pick sets the parameter and still calls onChange.
    int changed = -1;
    selector.onChange = [&changed] (int index) { changed = index; };
    selector.pick (1);
    CHECK (placement.getIndex() == 1);
    CHECK (changed == 1);
    // A caption makes room over the button; the help line follows the choice.
    CHECK (selector.idealHeight() == static_cast<int> (staple::tokens::tab::selectorHeight));
    selector.setCaption ("Style");
    CHECK (selector.idealHeight() == static_cast<int> (staple::tokens::tab::selectorHeight) + staple::ViewSelector::captionHeight);
    juce::StringArray lines;
    for (int i = 0; i < placement.choices.size(); ++i)
        lines.add ("line " + juce::String (i));
    selector.setChoiceHelp (lines);
    CHECK (staple::helpTextOf (selector) == "Placement: line 1");
    host.set (TestProcessor::placementId, 0.0f);
    host.settle();
    CHECK (staple::helpTextOf (selector) == "Placement: line 0");
}

// Renders a captioned selector on a choice parameter (choice-selector), at rest and hovered, at 2x.
TEST_CASE ("Choice selector snapshot: a captioned selector at rest and hovered", "[.screens]")
{
    harness::OpenEditor<TestProcessor> host;
    staple::ViewSelector rest ("Style"), hovered ("Style");
    for (auto* v : { &rest, &hovered })
    {
        v->attach (dynamic_cast<juce::AudioParameterChoice&> (host.parameter (TestProcessor::placementId)));
        v->setCaption ("Style");
        v->setSize (132, v->idealHeight());
    }
    const auto image = harness::paintImage (600, 2 * (rest.getHeight() + 20), [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.addTransform (juce::AffineTransform::translation (10.0f, 10.0f));
        rest.paintButton (g, false, false);
        g.addTransform (juce::AffineTransform::translation (150.0f, 0.0f));
        hovered.paintButton (g, true, false);
    });
    harness::writeSnapshot (image, "choice-selector");
}

TEST_CASE ("A view selector keeps its choice inside its choices, ignores picks just outside them, and opens no menu with none")
{
    staple::ViewSelector selector;
    selector.setChoices ({ "Tail", "Room", "Field", "Frequency" });
    int calls = 0;
    selector.onChange = [&calls] (int) { ++calls; };
    selector.setCurrent (3);
    CHECK (selector.getCurrent() == 3);
    selector.setChoices ({ "Tail", "Room" });
    CHECK (selector.getCurrent() == 1);
    CHECK (selector.currentName() == "Room");
    CHECK (calls == 0);
    selector.setCurrent (-1);
    CHECK (selector.getCurrent() == 0);
    selector.setCurrent (9);
    CHECK (selector.getCurrent() == 1);
    selector.pick (-1);
    selector.pick (2);
    CHECK (selector.getCurrent() == 1);
    CHECK (calls == 0);
    selector.setChoices ({});
    CHECK (selector.getCurrent() == 0);
    CHECK (selector.currentName().isEmpty());
    selector.showMenu();
    CHECK_FALSE (selector.isMenuOpen());
    CHECK (selector.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK_FALSE (selector.isMenuOpen());
    selector.pick (0);
    CHECK (calls == 0);
}

TEST_CASE ("A view selector's help falls back to its title, leaves an owner's help alone without lines, and a second attach drops the first parameter")
{
    staple::ViewSelector selector ("View");
    selector.setChoices ({ "Tail", "Room", "Field" });
    staple::setHelp (selector, "Own help");
    selector.setCurrent (1);
    CHECK (staple::helpTextOf (selector) == "Own help");
    selector.setChoiceHelp ({ "Tail line", "" });
    CHECK (staple::helpTextOf (selector) == "View");
    selector.setCurrent (0);
    CHECK (staple::helpTextOf (selector) == "View: Tail line");
    selector.setCurrent (2);
    CHECK (staple::helpTextOf (selector) == "View");

    harness::OpenEditor<TestProcessor> host;
    auto& placement = dynamic_cast<juce::AudioParameterChoice&> (host.parameter (TestProcessor::placementId));
    auto& shape = dynamic_cast<juce::AudioParameterChoice&> (host.parameter (TestProcessor::shapeId));
    staple::ViewSelector attached ("Shape");
    attached.attach (placement);
    attached.attach (shape);
    CHECK (attached.getChoices() == shape.choices);
    host.set (TestProcessor::placementId, 3.0f);
    host.settle();
    CHECK (attached.getCurrent() == 0);
    host.set (TestProcessor::shapeId, 2.0f);
    host.settle();
    CHECK (attached.getCurrent() == 2);
}
