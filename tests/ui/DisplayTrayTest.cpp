// staple::ControlGroups, the captioned control groups (ControlGroups.h), and staple::DisplayTray, a display's tray
// (DisplayTray.h), as limiter1's advanced tray uses them.

#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/controls/ControlGroups.h"
#include "plugkit/ui/staple/controls/DisplayTray.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE ("Control groups: captions over their cells, a hairline between groups, none overlapping, spread when wider")
{
    juce::ScopedJuceInitialiser_GUI juce;
    std::array<juce::Component, 5> controls;
    staple::ControlGroups groups;
    groups.setCellSize (60, 70, 6);
    groups.setGroups ({ { "Timing", { &controls[0], &controls[1], &controls[2] } }, { "Channel Linking", { &controls[3] } }, { "Clip", { &controls[4] }, 48 } });
    CHECK (groups.numGroups() == 3);
    for (auto& control : controls)
        CHECK (control.getParentComponent() == &groups);
    CHECK (groups.idealHeight() == staple::ControlGroups::captionHeight + staple::ControlGroups::captionGap + 70);

    groups.setBounds (0, 0, groups.idealWidth(), groups.idealHeight());
    const auto lines = groups.dividers();
    REQUIRE (lines.size() == 2);
    // Each group's cells sit under its caption, and the lines fall between the groups.
    for (int i = 0; i < 3; ++i)
        CHECK (groups.captionArea (i).getBottom() <= controls[i == 0 ? 0 : (i == 1 ? 3 : 4)].getY());
    CHECK (controls[0].getRight() < controls[1].getX());
    CHECK (controls[2].getRight() < lines[0].getX());
    CHECK (lines[0].getRight() < controls[3].getX());
    CHECK (controls[3].getRight() < lines[1].getX());
    CHECK (controls[4].getWidth() == 48);
    // "CHANNEL LINKING" is wider than its one cell: the group takes the caption's width, its cell centred under it.
    CHECK (groups.groupArea (1).getWidth() > 60);
    CHECK (std::abs (controls[3].getBounds().getCentreX() - groups.groupArea (1).getCentreX()) <= 1);
    CHECK (groups.groupArea (2).getRight() == groups.getWidth());

    const int left = controls[3].getX();
    groups.setSize (groups.idealWidth() + 100, groups.idealHeight());
    CHECK (controls[3].getX() == left + 50);
    CHECK (groups.groupArea (2).getRight() == groups.getWidth());

    harness::paintImage (groups.getWidth(), groups.getHeight(), [&] (juce::Graphics& g) { groups.paintEntireComponent (g, false); });
}

TEST_CASE ("A display's tray laid out exactly, and in trays too small for its card")
{
    juce::ScopedJuceInitialiser_GUI juce;
    staple::DisplayTray tray ("Advanced");
    juce::Component content;
    tray.setContent (&content, { 400, 100 });
    tray.setBounds (0, 0, 800, 400);
    tray.setOpen (true, false);
    CHECK (tray.cardSize ({ 400, 100 }) == juce::Point<int> (452, 126));
    CHECK (tray.cardArea() == juce::Rectangle<int> (10, 264, 452, 126));
    CHECK (tray.shownCardArea() == juce::Rectangle<int> (10, 264, 452, 126));
    CHECK (tray.tabArea() == juce::Rectangle<int> (10, 366, 28, 24));
    CHECK (content.getBounds() == juce::Rectangle<int> (28, 278, 400, 100));
    CHECK (tray.closeTab().getBounds() == juce::Rectangle<int> (436, 268, 22, 22));
    CHECK (content.getAlpha() == 1.0f);

    tray.setOpen (false, false);
    CHECK (tray.shownCardArea().getWidth() == 0);

    tray.setSize (300, 100);
    CHECK (tray.cardArea() == juce::Rectangle<int> (10, 10, 280, 80));
    tray.setSize (15, 15);
    CHECK (tray.cardArea().getWidth() == 0);
    CHECK (tray.cardArea().getHeight() == 0);

    tray.setSize (30, 200);
    CHECK (tray.hitTest (30, 170));
    tray.setOpen (true, false);
    CHECK (tray.cardArea() == juce::Rectangle<int> (10, 64, 10, 126));
    CHECK (tray.hitTest (15, 170));
    CHECK_FALSE (tray.hitTest (30, 170));
}

TEST_CASE ("A display's tray opened off screen lands at once, and new content replaces the old")
{
    juce::ScopedJuceInitialiser_GUI juce;
    staple::DisplayTray tray ("Advanced");
    juce::Component a, b;
    tray.setContent (&a, { 400, 100 });
    tray.setBounds (0, 0, 800, 400);
    // The tray is on no window, so the slide jumps instead of easing.
    tray.setOpen (true, true);
    CHECK (tray.openness() == 1.0f);
    CHECK (a.getAlpha() == 1.0f);
    CHECK (staple::Tween::numberEasing() == 0);

    tray.setContent (&b, { 200, 50 });
    CHECK (a.getParentComponent() == nullptr);
    CHECK (b.getParentComponent() == &tray);
    CHECK (b.isVisible());
    CHECK (b.getBounds() == juce::Rectangle<int> (28, 328, 200, 50));
    CHECK (tray.closeTab().getBounds() == juce::Rectangle<int> (236, 318, 22, 22));

    tray.setContent (nullptr, { 0, 0 });
    CHECK (tray.content() == nullptr);
    CHECK (b.getParentComponent() == nullptr);
    CHECK (tray.cardArea() == juce::Rectangle<int> (10, 364, 52, 26));

    CHECK (tray.closeTab().getTitle() == "Close Advanced");
}

TEST_CASE ("A display's tray: a tab at the bottom-left opens the card over the display's foot; the close tab shuts it")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component content;
    staple::DisplayTray tray ("Advanced");
    tray.setContent (&content, { 400, 100 });
    tray.setBounds (0, 0, 800, 400);
    CHECK_FALSE (tray.isOpen());
    CHECK (tray.openTab().isVisible());
    CHECK_FALSE (content.isVisible());
    CHECK_FALSE (tray.closeTab().isVisible());
    CHECK (tray.openTab().getTitle() == "Open Advanced");
    // The tab sits at the bottom-left; elsewhere clicks go through to the display.
    const auto tab = tray.tabArea();
    CHECK (tab.getX() == staple::DisplayTray::margin);
    CHECK (tab.getBottom() == 400 - staple::DisplayTray::margin);
    CHECK (tray.hitTest (tab.getCentreX(), tab.getCentreY()));
    CHECK_FALSE (tray.hitTest (400, 200));
    CHECK_FALSE (tray.hitTest (200, 350));

    bool told = false, opened = false;
    tray.onToggled = [&] (bool open) {
        told = true;
        opened = open;
    };
    tray.openTab().onClick();
    CHECK (told);
    CHECK (opened);
    CHECK (tray.isOpen());
    tray.setOpen (true, false);
    CHECK (tray.openness() >= 1.0f);
    CHECK_FALSE (tray.openTab().isVisible());
    CHECK (tray.closeTab().isVisible());
    CHECK (content.isVisible());
    const auto card = tray.cardArea();
    CHECK (card.getWidth() == staple::DisplayTray::cardSize ({ 400, 100 }).x);
    CHECK (card.getBottom() == 400 - staple::DisplayTray::margin);
    CHECK (card.contains (content.getBounds()));
    CHECK (card.contains (tray.closeTab().getBounds()));
    CHECK_FALSE (content.getBounds().intersects (tray.closeTab().getBounds()));
    CHECK (tray.hitTest (200, 350));

    harness::paintImage (tray.getWidth(), tray.getHeight(), [&] (juce::Graphics& g) { tray.paintEntireComponent (g, false); });

    told = false;
    tray.closeTab().onClick();
    CHECK (told);
    CHECK_FALSE (opened);
    CHECK_FALSE (tray.isOpen());
    // setOpen shows a state without reporting it.
    told = false;
    tray.setOpen (true, false);
    CHECK_FALSE (told);
    tray.setOpen (false, false);
    CHECK (tray.openness() <= 0.0f);
    CHECK (tray.openTab().isVisible());
    CHECK_FALSE (content.isVisible());
}

TEST_CASE ("Control groups lay out exactly: cells, an empty cell kept, the hairline, centred in a taller row")
{
    juce::ScopedJuceInitialiser_GUI juce;
    std::array<juce::Component, 4> c;
    staple::ControlGroups groups;
    groups.setCellSize (40, 50, 4);
    groups.setGroups ({ { "A", { &c[0], &c[1] } }, { "B", { &c[2], nullptr, &c[3] }, 30 } });
    CHECK (groups.idealWidth() == 215);
    CHECK (groups.idealHeight() == 74);

    groups.setBounds (0, 0, 215, 74);
    CHECK (c[0].getBounds() == juce::Rectangle<int> (0, 24, 40, 50));
    CHECK (c[1].getBounds() == juce::Rectangle<int> (44, 24, 40, 50));
    CHECK (c[2].getBounds() == juce::Rectangle<int> (117, 24, 30, 50));
    CHECK (c[3].getBounds() == juce::Rectangle<int> (185, 24, 30, 50));
    CHECK (groups.groupArea (1) == juce::Rectangle<int> (117, 0, 98, 74));
    const auto lines = groups.dividers();
    REQUIRE (lines.size() == 1);
    CHECK (lines[0] == juce::Rectangle<int> (100, 9, 1, 65));

    groups.setSize (266, 95);
    CHECK (c[0].getBounds() == juce::Rectangle<int> (0, 34, 40, 50));
    CHECK (c[3].getBounds() == juce::Rectangle<int> (236, 34, 30, 50));
    CHECK (groups.groupArea (1).getRight() == 266);
}

TEST_CASE ("Control groups: one group centred, and new groups replace the old at once")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component c0, c1;
    staple::ControlGroups groups;
    groups.setCellSize (40, 50, 4);
    groups.setGroups ({ { "A", { &c0 } } });
    groups.setBounds (0, 0, 100, 74);
    CHECK (c0.getBounds() == juce::Rectangle<int> (30, 24, 40, 50));
    CHECK (groups.dividers().empty());

    groups.setGroups ({ { "B", { &c1 } } });
    CHECK (c0.getParentComponent() == nullptr);
    CHECK (c1.getParentComponent() == &groups);
    CHECK (c1.getBounds() == juce::Rectangle<int> (30, 24, 40, 50));
}
