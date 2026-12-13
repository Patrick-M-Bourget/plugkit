// New in plugkit: the footer's Advanced toggle (FooterAdvanced.h) and the control row's even spread (staple/Layout.h).

#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Layout.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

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

TEST_CASE ("The footer's Advanced toggle is exactly its text, padding and chevron wide, and toggling it in code changes its tooltip but calls no onToggle")
{
    juce::ScopedJuceInitialiser_GUI gui;
    plugkit::ui::FooterAdvanced advanced;
    const float text = juce::GlyphArrangement::getStringWidth (staple::font (staple::tokens::size::fs3, staple::Weight::medium), "Advanced");
    CHECK (advanced.getIdealWidth() == static_cast<int> (std::ceil (text + 12.0f + 10.0f + 8.0f + 10.0f)));

    // The screen-reader checks (role button, checkable, checked while open) are not checked here: JUCE hands back
    // a component's accessibility handler only to a windowed component (Component::getAccessibilityHandler() is
    // nullptr without a peer), and this toggle is not in a window.
    CHECK (advanced.getTooltip() == "Show the fine-tuning controls");

    int calls = 0;
    advanced.onToggle = [&] (bool) { ++calls; };
    advanced.setOpen (true);
    CHECK (advanced.getTooltip() == "Hide the fine-tuning controls");
    advanced.setOpen (false);
    CHECK (advanced.getTooltip() == "Show the fine-tuning controls");
    CHECK (calls == 0);
}

TEST_CASE ("The footer's Advanced toggle fills fill2 only while open, and never its hover fill then")
{
    juce::ScopedJuceInitialiser_GUI gui;
    plugkit::ui::FooterAdvanced advanced;
    const auto w = advanced.getIdealWidth();
    const auto h = plugkit::ui::FooterAdvanced::height;
    advanced.setBounds (0, 0, w, h);
    auto pixel = [&] (bool hi, bool down) {
        const auto image = harness::paintImage (w, h, [&] (juce::Graphics& g) { advanced.paintButton (g, hi, down); });
        return image.getPixelAt (3, h / 2);
    };
    // Closed: no fill at all without a hover, a hover fills fill1 (no text in the 12 px padding).
    CHECK (pixel (false, false).getAlpha() == 0);
    CHECK (pixel (true, false).getAlpha() > 0);
    const auto closedHovered = pixel (true, false);

    advanced.setOpen (true);
    // Pin the open state to fill2 itself: a plain fill of the same harness is the reference.
    const auto fill2 = harness::paintImage (w, h, [&] (juce::Graphics& g) { g.fillAll (staple::tokens::colour::fill2); })
                        .getPixelAt (3, h / 2);
    CHECK (pixel (false, false) == fill2);
    CHECK (pixel (false, false) == pixel (true, false));
    CHECK (pixel (false, false) == pixel (false, true));
    CHECK (pixel (false, false) != closedHovered);
}

TEST_CASE ("A control row gives an odd spare pixel to its left end, and a row too narrow starts at 0")
{
    // 467 wide, 3 groups of 100, 200 and 100 at least 30 apart: 7 spare (460 needed), 1 per space, and the
    // 3 left over split 1 to the left end and 2 to the right: ends 2 and 3, gaps 31.
    CHECK (staple::spreadEvenly (467, { 100, 200, 100 }, 30) == std::vector<int> { 2, 133, 364 });
    // 300 wide, 460 needed: no spare, groups minGap apart from the left.
    CHECK (staple::spreadEvenly (300, { 100, 200, 100 }, 30) == std::vector<int> { 0, 130, 360 });
}
