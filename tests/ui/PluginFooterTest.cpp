// New in plugkit: the footer row every plugin built for itself (PluginFooter.h): where its pieces and the plugin's
// items sit, their Tab order, what the Output readout shows from the plugin's reading, and a plugin's own tick.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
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
        c.globalBypassId = plugkit::test::TestProcessor::globalBypassId;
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

TEST_CASE ("A plugin footer lays out Global Bypass and the left items from the left, and the UI Scale menu, view switch, Output readout and right items from the right")
{
    Host host;
    Footer footer (host, true, true);
    footer.setSize (900, 40);
    CHECK (footer.getName() == "Footer");

    const auto& bypass = footer.globalBypass();
    CHECK (bypass.getX() == footer::inset);
    CHECK (bypass.getHeight() == footer::itemHeight);
    CHECK (footer.leftItem.getX() == bypass.getRight() + footer::gap);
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

TEST_CASE ("A plugin footer's Tab order runs left to right: Global Bypass, left items, right items, Output, view switch, UI Scale")
{
    Host host;
    Footer footer (host, true, true);
    const juce::Component* order[] = { &footer.globalBypass(), &footer.leftItem, &footer.rightItem, &footer.outputReadout(),
                                        &footer.viewSwitch(), &footer.uiScaleMenu() };
    for (int i = 0; i < 6; ++i)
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

TEST_CASE ("Plugin footer tick: Global Bypass and Output Gain tick at once, and Global Bypass lays the footer out again")
{
    Host host;
    Footer footer (host, false, false);
    footer.setSize (900, 40);
    const int ticksAtStart = footer.ticks;
    CHECK (footer.leftItem.getX() == 52);

    juce::RangedAudioParameter& parameter = *host.processor.parameterState().getParameter (plugkit::test::TestProcessor::globalBypassId);
    parameter.setValueNotifyingHost (1.0f);
    harness::settle (20);
    CHECK (footer.ticks == ticksAtStart + 1);
    CHECK (footer.globalBypass().isBypassedLabelShown());
    CHECK (footer.leftItem.getX() == footer.globalBypass().getRight() + footer::gap);
    CHECK (footer.leftItem.getX() > 52);

    host.reading = { -6.0, true };
    juce::RangedAudioParameter& outputGain = *host.processor.parameterState().getParameter (plugkit::ui::OutputParameterIds {}.outputGain);
    outputGain.setValueNotifyingHost (outputGain.convertTo0to1 (-6.0f));
    harness::settle (20);
    CHECK (footer.ticks == ticksAtStart + 2);
    CHECK (footer.outputReadout().getButtonText() == plugkit::ui::outputReadoutText (-6.0, plugkit::ui::outputGainSilentDb));
    CHECK (footer.outputReadout().isNotApplied());

    parameter.setValueNotifyingHost (0.0f);
    harness::settle (20);
    CHECK (footer.leftItem.getX() == 52);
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

    // An item that changes its width on the tick has the footer lay itself out again.
    footer.leftItem.setBounds ({});
    footer.widen = true;
    footer.refresh();
    CHECK (footer.leftItem.getWidth() == footer.leftItem.getIdealWidth());
}

TEST_CASE ("Plugin footer squeeze: with no right items a squeezed left item stops a gap before the Output readout")
{
    Host host;
    plugkit::ui::PluginFooter footer (host.processor, host.processor.parameterState(), host.processor.sessionState(), host.config (false, false));
    juce::Component item;
    footer.addLeft (item, [] { return 100; });
    footer.setSize (900, 40);
    CHECK (item.getWidth() == 100);
    CHECK (item.getX() == footer.globalBypass().getRight() + footer::gap);
    const auto Wo = footer.outputReadout().getWidth();
    footer.setSize (162 + Wo, 40);
    CHECK (item.getWidth() == 40);
    CHECK (item.getRight() == footer.outputReadout().getX() - footer::gap);
}

TEST_CASE ("Plugin footer squeeze: two items a side, in order and in Tab order, the left ones taking what is left")
{
    Host host;
    plugkit::ui::PluginFooter footer (host.processor, host.processor.parameterState(), host.processor.sessionState(), host.config (false, false));
    juce::Component left1, left2, right1, right2;
    footer.addLeft (left1, [] { return 100; });
    footer.addLeft (left2, [] { return 60; });
    footer.addRight (right1, [] { return 70; });
    footer.addRight (right2, [] { return 50; });
    footer.setSize (900, 40);

    const int leftStart = footer.globalBypass().getRight() + footer::gap;
    CHECK (left1.getX() == leftStart);
    CHECK (left1.getWidth() == 100);
    CHECK (left2.getX() == left1.getRight() + footer::gap);
    CHECK (left2.getWidth() == 60);
    CHECK (right2.getRight() == footer.outputReadout().getX() - footer::gap);
    CHECK (right1.getRight() == right2.getX() - footer::gap);
    CHECK (footer.globalBypass().getExplicitFocusOrder() == 1);
    CHECK (left1.getExplicitFocusOrder() == 2);
    CHECK (left2.getExplicitFocusOrder() == 3);
    CHECK (right1.getExplicitFocusOrder() == 4);
    CHECK (right2.getExplicitFocusOrder() == 5);
    CHECK (footer.outputReadout().getExplicitFocusOrder() == 6);
    CHECK (footer.uiScaleMenu().getExplicitFocusOrder() == 7);

    const auto Wo = footer.outputReadout().getWidth();

    footer.setSize (456 + Wo, 40);
    CHECK (left1.getWidth() == 100);
    CHECK (left1.getRight() == leftStart + 100);
    CHECK (left2.getWidth() == 60);
    CHECK (left2.getRight() == right1.getX() - footer::gap);

    footer.setSize (455 + Wo, 40);
    CHECK (left1.getWidth() == 100);
    CHECK (left2.getWidth() == 59);
    CHECK (left2.getRight() == right1.getX() - footer::gap);

    footer.setSize (328 + Wo, 40);
    CHECK (left1.getWidth() == 50);
    CHECK (left1.getRight() == leftStart + 50);
    CHECK (left2.getWidth() == 0);
    CHECK (left2.getRight() == right1.getX() - footer::gap);
}
