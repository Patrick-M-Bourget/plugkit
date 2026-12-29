// New in plugkit: the footer row every plugin built for itself (PluginFooter.h): where its pieces and the plugin's
// items sit, their Tab order, what the Output readout shows from the plugin's reading, and a plugin's own tick.

#include "TestProcessor.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/FooterAdvanced.h"
#include "plugkit/ui/OutputParameters.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace
{
namespace footer = staple::tokens::footer;

// The test processor with the Output section's parameters and the Compact view.
struct Host
{
    juce::ScopedJuceInitialiser_GUI juce;
    plugkit::test::TestProcessor processor { {}, {}, true, true, true, true };
    plugkit::ui::PluginFooter::Reading reading;

    plugkit::ui::PluginFooter::Config config (bool popover, bool viewSwitch)
    {
        plugkit::ui::PluginFooter::Config c;
        c.outputGainId = plugkit::ui::OutputParameterIds {}.outputGain;
        c.read = [this] { return reading; };
        if (popover)
            c.popover = plugkit::ui::OutputPopover::Options {};
        c.viewSwitch = viewSwitch;
        return c;
    }
};

// A plugin's footer: a left item and a right item, and a counter on its own tick.
struct Footer final : plugkit::ui::PluginFooter
{
    Footer (Host& host, bool popover, bool viewSwitch)
        : PluginFooter (host.processor, host.processor.parameterState(), host.processor.sessionState(), host.config (popover, viewSwitch))
    {
        addLeft (leftItem);
        addRight (rightItem);
        refresh();
    }

    bool tickItems (const Reading& reading) override
    {
        ++ticks;
        last = reading;
        return widen;
    }

    plugkit::ui::FooterAdvanced leftItem, rightItem;
    int ticks = 0;
    Reading last;
    bool widen = false;
};
} // namespace

TEST_CASE ("A plugin footer lays out the left items from the left, and the UI Scale menu, view switch, Output readout and right items from the right")
{
    Host host;
    Footer footer (host, true, true);
    footer.setSize (900, 40);
    CHECK (footer.getName() == "Footer");

    CHECK (footer.leftItem.getX() == footer::inset);
    CHECK (footer.leftItem.getWidth() == footer.leftItem.getIdealWidth());

    const auto& uiScale = footer.uiScaleMenu();
    CHECK (uiScale.getRight() == 900 - footer::inset);
    CHECK (uiScale.getWidth() == footer::itemHeight);
    CHECK (footer.viewSwitch().getRight() == uiScale.getX() - footer::gap);
    CHECK (footer.outputReadout().getRight() == footer.viewSwitch().getX() - footer::gap);
    CHECK (footer.outputReadout().getWidth() >= footer::outputWidth);
    CHECK (footer.rightItem.getRight() == footer.outputReadout().getX() - footer::gap);
    CHECK (footer.rightItem.getWidth() == footer.rightItem.getIdealWidth());
}

TEST_CASE ("Mode changes can reveal either footer group without a window resize")
{
    Host host;
    Footer footer (host, true, true);
    footer.leftItem.setVisible (false);
    footer.rightItem.setVisible (false);
    footer.setSize (900, 40);
    footer.leftItem.setVisible (true);
    footer.refresh();
    CHECK (footer.leftItem.getWidth() == footer.leftItem.getIdealWidth());
    footer.rightItem.setVisible (true);
    footer.refresh();
    CHECK (footer.rightItem.getWidth() == footer.rightItem.getIdealWidth());
    CHECK (footer.rightItem.getRight() == footer.outputReadout().getX() - footer::gap);
}

TEST_CASE ("A plugin footer's Tab order runs left to right: left items, right items, Output, view switch, UI Scale")
{
    Host host;
    Footer footer (host, true, true);
    const juce::Component* order[] = { &footer.leftItem, &footer.rightItem, &footer.outputReadout(),
                                        &footer.viewSwitch(), &footer.uiScaleMenu() };
    for (int i = 0; i < 5; ++i)
        CHECK (order[i]->getExplicitFocusOrder() == i + 1);
}

TEST_CASE ("Without a view switch the Output readout sits beside the UI Scale menu, and without a popover it opens none")
{
    Host host;
    Footer footer (host, false, false);
    footer.setSize (900, 40);
    CHECK (footer.outputReadout().getRight() == footer.uiScaleMenu().getX() - footer::gap);
    CHECK (footer.uiScaleMenu().getExplicitFocusOrder() == footer.outputReadout().getExplicitFocusOrder() + 1);
}

TEST_CASE ("A plugin footer's Output readout shows the plugin's reading on the tick, not applied while it says so, and calls the plugin's own tick")
{
    Host host;
    Footer footer (host, true, false);
    footer.setSize (900, 40);
    const int ticksAtStart = footer.ticks;
    CHECK (ticksAtStart >= 1);
    CHECK (footer.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (0.0, plugkit::ui::outputGainSilentDb));

    host.reading = { -6.0, true };
    footer.refresh();
    CHECK (footer.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (-6.0, plugkit::ui::outputGainSilentDb));
    CHECK (footer.ticks == ticksAtStart + 1);
    CHECK (footer.last.outputDb == -6.0);
    CHECK (footer.last.notApplied);
    host.reading.parallel = true;
    footer.refresh();
    CHECK (footer.outputReadout().getButtonText().startsWith ("|| "));
    host.reading.parallel = false;
    footer.refresh();
    CHECK_FALSE (footer.outputReadout().getButtonText().startsWith ("|| "));

    // An item that changes its width on the tick has the footer lay itself out again.
    footer.leftItem.setBounds ({});
    footer.widen = true;
    footer.refresh();
    CHECK (footer.leftItem.getWidth() == footer.leftItem.getIdealWidth());
}

TEST_CASE ("Output reserves space for gain changes and only shows an arrow when it opens a panel")
{
    Host host;
    Footer panel (host, true, true), plain (host, false, true);
    panel.setSize (900, 30);
    plain.setSize (900, 30);
    const auto location = panel.outputReadout().getBounds();
    CHECK (panel.outputReadout().getIdealWidth() > plain.outputReadout().getIdealWidth());
    for (const double db : { -80.0, -17.5, 0.0, 8.0, 36.0 })
    {
        host.reading.outputDb = db;
        panel.refresh();
        CHECK (panel.outputReadout().getBounds() == location);
        CHECK_FALSE (panel.outputReadout().isShrunk());
    }
}

TEST_CASE ("Output points to Mix in the helper and accessible help, including with Auto Gain and bypass")
{
    Host host;
    Footer panel (host, true, false), plain (host, false, false);
    auto& out = panel.outputReadout();
    auto* mix = panel.outputPopover().mixKnob();
    REQUIRE (mix != nullptr);
    CHECK (mix->getHelpText().contains ("100% wet"));
    CHECK (mix->getHelpText() == staple::helpTextOf (*mix));
    CHECK (out.getTitle() == "Output");
    CHECK (out.getHelpText().contains ("Return for Mix"));
    CHECK_FALSE (staple::helpTextOf (plain.outputReadout()).contains ("Mix"));
    CHECK_FALSE (plain.outputReadout().getHelpText().contains ("Mix"));
    for (const bool bypass : { false, true })
    {
        host.reading = { 1.0, bypass, false, 3.0 };
        panel.refresh();
        CHECK (staple::helpTextOf (out).contains (out.getHelpText()));
        CHECK (out.getDescription().contains ("Auto Gain") == ! bypass);
    }
}

TEST_CASE ("Footer keeps manual trim stable as compensation changes and clears help on bypass")
{
    Host host;
    Footer footer (host, true, false);
    auto& out = footer.outputReadout();
    for (double correction : { 3.0, -2.5, 0.0 })
    {
        host.reading = { 1.0, false, false, correction };
        footer.refresh();
        CHECK (out.getButtonText() == "+1.0 dB");
        CHECK (staple::helpTextOf (out).contains ("Auto Gain") == (correction != 0.0));
        if (correction != 0.0)
            CHECK (out.getDescription().contains (plugkit::ui::outputReadoutText (correction)));
    }
    host.reading = { 0.0, true, false, 3.0 };
    footer.refresh();
    CHECK (out.getDescription().isEmpty());
    CHECK_FALSE (staple::helpTextOf (out).contains ("Auto Gain"));
}

TEST_CASE ("Footer pressure spends whitespace before using an explicit compact value")
{
    Host host;
    plugkit::ui::PluginFooter panel (host.processor, host.processor.parameterState(), host.processor.sessionState(), host.config (false, false));
    plugkit::ui::FooterReadout value ("Timing", "Timing", "");
    value.setButtonText ("Timing 125 ms");
    value.makeDraggable ("Timing", "");
    juce::Component summary;
    panel.addLeft (value);
    panel.addRight (summary, [] { return 150; }, [] { return 90; });
    panel.setSize (500, 40);
    const int exact = panel.getWidth() - (summary.getX() - value.getRight() - footer::gap);
    for (const int reduction : { 1, 50, 0 })
    {
        panel.setSize (exact - reduction, 40);
        CHECK_FALSE (value.isShrunk());
        CHECK (summary.getWidth() == (reduction == 50 ? 90 : 150));
        CHECK (summary.getX() >= value.getRight() + 4);
    }
}

TEST_CASE ("Plugin footer tick: the plugin's silent bottom, not applied, and a new layout only when the text changes")
{
    Host host;
    auto c = host.config (false, false);
    c.outputSilentDb = -20.0;
    plugkit::ui::PluginFooter footer (host.processor, host.processor.parameterState(), host.processor.sessionState(), c);
    juce::Component item;
    footer.addLeft (item, [] { return 100; });
    footer.setSize (900, 40);

    host.reading = { -20.0, true };
    footer.refresh();
    CHECK (footer.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (-std::numeric_limits<double>::infinity()));
    CHECK (footer.outputReadout().getButtonText() != plugkit::ui::outputReadoutText (-20.0));
    CHECK (footer.outputReadout().isNotApplied());

    host.reading = { -19.9, false };
    footer.refresh();
    CHECK (footer.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (-19.9));
    CHECK_FALSE (footer.outputReadout().isNotApplied());

    // An unchanged text lays the footer out no more, so an item set to no width keeps it.
    item.setBounds ({});
    footer.refresh();
    CHECK (item.getWidth() == 0);

    host.reading = { -12.0, false };
    footer.refresh();
    CHECK (item.getWidth() == 100);
}

TEST_CASE ("The Output Gain attachment refreshes the footer immediately and bypass keeps the left anchor in place")
{
    Host host;
    Footer panel (host, false, false);
    panel.setSize (900, 40);
    const int x = panel.leftItem.getX();
    const int ticks = panel.ticks;
    auto& state = host.processor.parameterState();
    auto& gain = *state.getParameter (plugkit::ui::OutputParameterIds {}.outputGain);
    host.reading = { -6.0, false };
    gain.setValueNotifyingHost (gain.convertTo0to1 (-6.0f));
    CHECK (panel.ticks == ticks + 1);
    CHECK (panel.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (-6.0, plugkit::ui::outputGainSilentDb));
    state.getParameter (plugkit::test::TestProcessor::globalBypassId)->setValueNotifyingHost (1.0f);
    host.reading.notApplied = true;
    panel.refresh();
    CHECK (panel.outputReadout().isNotApplied());
    CHECK (panel.leftItem.getX() == x);
}
