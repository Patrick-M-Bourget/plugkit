// The suite's main row of large knobs, with eq1's slide-out panel opening beside one of them (limiter1's Ceiling and
// Inflate, comp1's Comp).

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/HeroRow.h"

#include <catch2/catch_test_macros.hpp>

using plugkit::test::TestProcessor;

namespace
{
namespace slideOut = staple::tokens::slideOut;
using staple::HeroRow;

struct Row : harness::OpenEditor<TestProcessor>
{
    Row()
    {
        row.add (first);
        row.add (second, &panel, "Second Panel", "Opens the second's panel");
        row.add (third);
        editor->addAndMakeVisible (row);
        row.setBounds (0, 0, 800, row.idealHeight());
    }
    ~Row() { editor->removeChildComponent (&row); }

    staple::HeroControl first { "First", "", staple::tokens::knob::gain }, second { "Second", "", staple::tokens::knob::gain },
        third { "Third", "", staple::tokens::knob::gain };
    staple::SlideOutPanel panel { -60.0, 0.0, "Ratio", "R", "Knee", "K" };
    HeroRow row;
};
} // namespace

TEST_CASE ("The hero row lays its heroes side by side, centred, with an opener right of the title of one that has a panel")
{
    Row host;
    auto& row = host.row;
    constexpr int width = staple::mainPanel::heroColumn, gap = staple::mainPanel::heroGap;
    CHECK (row.idealWidth() == staple::mainPanel::heroesWidth (3));
    CHECK (row.idealWidth() == 3 * width + 2 * gap);
    CHECK (row.faceCentreY() == host.first.knob().getBounds().getCentreY());
    CHECK (row.idealHeight() == host.first.idealHeight());
    const int left = 400 - row.idealWidth() / 2;
    CHECK (host.first.getBounds() == juce::Rectangle<int> (left, 0, width, host.first.idealHeight()));
    CHECK (host.second.getX() == left + width + gap);
    CHECK (host.third.getX() == left + 2 * (width + gap));

    REQUIRE (row.opener (host.second) != nullptr);
    CHECK (row.opener (host.first) == nullptr);
    auto& chevron = *row.opener (host.second);
    CHECK (chevron.getName() == "Second Panel");
    CHECK (chevron.getTitle() == "Second Panel");
    CHECK (chevron.getX() > host.second.getBounds().getCentreX());
    CHECK (chevron.getBounds().getCentreY() == host.second.titleTop() + staple::HeroControl::titleHeight / 2);
    CHECK_FALSE (host.panel.isVisible());
    CHECK_FALSE (row.isPanelOpen (host.second));
}

TEST_CASE ("A hero's panel opens right of its knob, centred on its face, and the heroes after it move aside")
{
    Row host;
    auto& row = host.row;
    int widthChanges = 0;
    std::vector<bool> shown;
    row.onWidthChange = [&] { ++widthChanges; };
    row.onPanelShown = [&] (staple::HeroControl& hero, bool open) {
        CHECK (&hero == &host.second);
        shown.push_back (open);
    };
    const int closedWidth = row.idealWidth();

    row.showPanel (host.second, true, false);
    CHECK (row.isPanelOpen (host.second));
    CHECK (host.panel.isVisible());
    CHECK (row.idealWidth() == staple::mainPanel::heroesWidth (3, HeroRow::openPanelWidth()));
    CHECK (row.idealWidth() == closedWidth + HeroRow::openPanelWidth());
    CHECK (widthChanges == 1);
    CHECK (shown == std::vector<bool> { true });
    const auto face = host.second.knob().getBounds() + host.second.getPosition();
    CHECK (host.panel.getBounds()
           == juce::Rectangle<int> (host.second.getRight() + HeroRow::panelGap, face.getCentreY() - slideOut::height / 2, slideOut::width,
                                    slideOut::height));
    CHECK (host.third.getX() == host.second.getRight() + HeroRow::openPanelWidth() + staple::mainPanel::heroGap);

    // Opening an open panel again tells no one; its » closes it, easing.
    row.showPanel (host.second, true, false);
    CHECK (shown.size() == 1);
    row.opener (host.second)->onClick();
    CHECK_FALSE (row.isPanelOpen (host.second));
    CHECK (shown == std::vector<bool> { true, false });
    REQUIRE (host.settleUntil ([] { return staple::Tween::numberEasing() == 0; }));
    CHECK_FALSE (host.panel.isVisible());
    CHECK (row.idealWidth() == closedWidth);
}

TEST_CASE ("Tab walks the hero row as it reads: each hero, then its opener, then its panel's controls, then the next hero")
{
    Row host;
    auto& row = host.row;
    row.showPanel (host.second, true, false);
    auto& chevron = *row.opener (host.second);
    CHECK (host.first.getExplicitFocusOrder() < host.second.getExplicitFocusOrder());
    CHECK (host.second.getExplicitFocusOrder() < chevron.getExplicitFocusOrder());
    CHECK (chevron.getExplicitFocusOrder() < host.panel.getExplicitFocusOrder());
    CHECK (host.panel.getExplicitFocusOrder() < host.third.getExplicitFocusOrder());
}

TEST_CASE ("Hero row edges: an opener's default name and help, its toggle state, two panels open, a hero with no panel")
{
    Row host;
    auto& row = host.row;
    // A fourth hero with a panel, added with neither an opener name nor help: its » takes the default name and no help.
    staple::HeroControl fourth { "Fourth", "", staple::tokens::knob::gain };
    staple::SlideOutPanel otherPanel { -60.0, 0.0, "Ratio", "R", "Knee", "K" };
    row.add (fourth, &otherPanel);

    int widthChanges = 0;
    std::vector<staple::HeroControl*> shownHeroes;
    std::vector<bool> shownOpens;
    row.onWidthChange = [&] { ++widthChanges; };
    row.onPanelShown = [&] (staple::HeroControl& hero, bool open) {
        shownHeroes.push_back (&hero);
        shownOpens.push_back (open);
    };

    // Names and help: the fourth's » is named from its title, and carries no help; the second's help is its line.
    REQUIRE (row.opener (fourth) != nullptr);
    CHECK (row.opener (fourth)->getName() == "Fourth Panel");
    CHECK (row.opener (fourth)->getTitle() == "Fourth Panel");
    CHECK (staple::helpTextOf (*row.opener (host.second)) == "Opens the second's panel");
    CHECK (staple::helpTextOf (*row.opener (fourth)).isEmpty());

    // The » sits just right of its hero's title, icon-sized.
    const int icon = staple::tokens::slideOut::icon;
    const int titleWidth = staple::textWidth (staple::readoutValueFont(), "Second");
    const auto& chevron = *row.opener (host.second);
    CHECK (chevron.getX() == host.second.getBounds().getCentreX() + titleWidth / 2 + 4);
    CHECK (chevron.getWidth() == icon);
    CHECK (chevron.getHeight() == icon);

    // A hero with no panel, and a stranger never added, open nothing and tell no one.
    staple::HeroControl stranger { "Stranger", "", staple::tokens::knob::gain };
    CHECK (row.opener (stranger) == nullptr);
    row.showPanel (host.first, true, false);
    row.showPanel (stranger, true, false);
    CHECK_FALSE (row.isPanelOpen (host.first));
    CHECK_FALSE (row.isPanelOpen (stranger));
    CHECK (widthChanges == 0);
    CHECK (shownHeroes.empty());

    // Two panels open at once: both take room and both »s report open.
    row.showPanel (host.second, true, false);
    row.showPanel (fourth, true, false);
    CHECK (row.isPanelOpen (host.second));
    CHECK (row.isPanelOpen (fourth));
    CHECK (row.opener (host.second)->getToggleState());
    CHECK (row.opener (fourth)->getToggleState());
    CHECK (row.idealWidth() == staple::mainPanel::heroesWidth (4, 2 * HeroRow::openPanelWidth()));
    CHECK (host.panel.isVisible());
    CHECK (otherPanel.isVisible());
    CHECK (shownHeroes == std::vector<staple::HeroControl*> { &host.second, &fourth });
    CHECK (shownOpens == std::vector<bool> { true, true });

    // Closing one leaves the other open and its room behind.
    row.showPanel (host.second, false, false);
    CHECK_FALSE (row.opener (host.second)->getToggleState());
    CHECK_FALSE (host.panel.isVisible());
    CHECK (row.isPanelOpen (fourth));
    CHECK (otherPanel.isVisible());
    CHECK (row.idealWidth() == staple::mainPanel::heroesWidth (4, HeroRow::openPanelWidth()));
    CHECK (shownHeroes == std::vector<staple::HeroControl*> { &host.second, &fourth, &host.second });
    CHECK (shownOpens == std::vector<bool> { true, true, false });
}
