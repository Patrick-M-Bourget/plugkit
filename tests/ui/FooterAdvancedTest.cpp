// New in plugkit: the footer's Advanced toggle (FooterAdvanced.h) and the control row's even spread (staple/Layout.h).

#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/staple/Layout.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("The footer's Advanced toggle reads Advanced, starts closed and is a focusable toggle titled for a screen reader")
{
    juce::ScopedJuceInitialiser_GUI gui;
    plugkit::ui::FooterAdvanced advanced;
    CHECK (advanced.getButtonText() == "Advanced");
    CHECK (advanced.getTitle() == "Advanced controls");
    CHECK_FALSE (advanced.isOpen());
    CHECK (advanced.getClickingTogglesState());
    CHECK (advanced.getWantsKeyboardFocus());
    CHECK (advanced.getTooltip() == "Show the fine-tuning controls");
    CHECK (plugkit::ui::FooterAdvanced::height == staple::tokens::footer::itemHeight);
    CHECK (advanced.getIdealWidth() > 0);
}

TEST_CASE ("A click on the footer's Advanced toggle opens and closes it and tells its owner; setOpen tells no one")
{
    juce::ScopedJuceInitialiser_GUI gui;
    plugkit::ui::FooterAdvanced advanced;
    int calls = 0;
    bool last = false;
    advanced.onToggle = [&] (bool open) {
        ++calls;
        last = open;
    };
    const int closedWidth = advanced.getIdealWidth();

    // As a click on it does (a test window gets no clicks: CODING_STANDARDS.md, "Editor behaviour").
    advanced.setToggleState (true, juce::sendNotificationSync);
    CHECK (advanced.isOpen());
    CHECK (calls == 1);
    CHECK (last);
    CHECK (advanced.getTooltip() == "Hide the fine-tuning controls");
    // The chevron turns, but the toggle keeps its width, so the footer doesn't shift.
    CHECK (advanced.getIdealWidth() == closedWidth);

    advanced.setToggleState (false, juce::sendNotificationSync);
    CHECK_FALSE (advanced.isOpen());
    CHECK (calls == 2);
    CHECK_FALSE (last);

    advanced.setOpen (true);
    CHECK (advanced.isOpen());
    CHECK (calls == 2);
    CHECK (advanced.getTooltip() == "Hide the fine-tuning controls");
}

TEST_CASE ("A control row shares its spare width equally between its groups and its two ends")
{
    // 600 wide, groups of 100, 200 and 100, at least 30 apart: 140 spare, 35 to each of the four spaces.
    CHECK (staple::spreadEvenly (600, { 100, 200, 100 }, 30) == std::vector<int> { 35, 200, 465 });
    // No spare width: minGap apart from the left.
    CHECK (staple::spreadEvenly (400, { 100, 200, 100 }, 30) == std::vector<int> { 0, 130, 360 });
    // One group sits centred.
    CHECK (staple::spreadEvenly (500, { 100 }, 30) == std::vector<int> { 200 });
    CHECK (staple::spreadEvenly (500, {}, 30).empty());
}
