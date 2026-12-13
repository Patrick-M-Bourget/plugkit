// staple::mainPanel, the main panel's row (MainPanelRow.h): a side control, the main knobs, a side control, hairlines
// between, centred and no wider than it needs.

#include "plugkit/ui/staple/controls/MainPanelRow.h"

#include <catch2/catch_test_macros.hpp>

namespace mainPanel = staple::mainPanel;

TEST_CASE ("The main panel's row: left side, knobs, right side, a hairline between each side and the knobs, centred")
{
    const juce::Rectangle<int> content { 100, 50, 800, 90 };
    const int heroes = mainPanel::heroesWidth (3);
    CHECK (heroes == 3 * mainPanel::heroColumn + 2 * mainPanel::heroGap);
    const auto row = mainPanel::layOut (content, 120, heroes, 140, 83, 28);

    CHECK (row.left.getWidth() == 120);
    CHECK (row.right.getWidth() == 140);
    CHECK (row.left.getHeight() == 28);
    CHECK (row.left.getCentreY() == 83);
    CHECK (row.right.getCentreY() == 83);
    CHECK (row.heroes.getX() == row.left.getRight() + mainPanel::sideGap);
    CHECK (row.right.getX() == row.heroes.getRight() + mainPanel::sideGap);
    CHECK (row.heroes.getY() == content.getY());
    CHECK (row.heroes.getHeight() == content.getHeight());

    // Centred: as much room left of the left side as right of the right side, within a pixel.
    CHECK (std::abs ((row.left.getX() - content.getX()) - (content.getRight() - row.right.getRight())) <= 1);
    CHECK (row.right.getRight() - row.left.getX() == mainPanel::rowWidth (120, heroes, 140));

    // A hairline in the middle of each gap, inset from the row's top and bottom.
    REQUIRE (row.dividers.size() == 2);
    CHECK (row.dividers[0].getX() == row.left.getRight() + mainPanel::sideGap / 2);
    CHECK (row.dividers[1].getX() == row.heroes.getRight() + mainPanel::sideGap / 2);
    for (const auto& d : row.dividers)
    {
        CHECK (d.getWidth() == 1);
        CHECK (d.getY() == content.getY() + mainPanel::dividerInset);
        CHECK (d.getBottom() == content.getBottom() - mainPanel::dividerInset);
    }
}

TEST_CASE ("Without sides, the main panel's row is the knobs alone, centred, with no hairline")
{
    const juce::Rectangle<int> content { 0, 0, 600, 90 };
    const int heroes = mainPanel::heroesWidth (2, 40);
    CHECK (heroes == 2 * mainPanel::heroColumn + mainPanel::heroGap + 40);
    const auto row = mainPanel::layOut (content, 0, heroes, 0, 40, 28);
    CHECK (row.left.isEmpty());
    CHECK (row.right.isEmpty());
    CHECK (row.dividers.empty());
    CHECK (row.heroes.getX() == content.getCentreX() - heroes / 2);
    CHECK (mainPanel::rowWidth (0, heroes, 0) == heroes);
}

TEST_CASE ("The slab is the row plus its padding and the room for a knob's chevron, and no wider")
{
    const int heroes = mainPanel::heroesWidth (3);
    CHECK (mainPanel::slabWidth (120, heroes, 140)
           == 120 + heroes + 140 + 2 * mainPanel::sideGap + 2 * staple::ControlSlab::paddingSide + mainPanel::extraRoom);
    CHECK (mainPanel::slabWidth (0, heroes, 0) == heroes + 2 * staple::ControlSlab::paddingSide + mainPanel::extraRoom);
}
