// New in plugkit: the footer's Global Bypass (FooterBypass.h), lifted from eq1's FooterBar.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/FooterBypass.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>

namespace
{

struct Bypass
{
    juce::ScopedJuceInitialiser_GUI gui;
    plugkit::test::TestProcessor processor;
    juce::RangedAudioParameter& parameter = *processor.parameterState().getParameter (plugkit::test::TestProcessor::globalBypassId);
    plugkit::ui::FooterBypass bypass { processor.parameterState(), plugkit::test::TestProcessor::globalBypassId };
    int changes = 0;
    bool lastOn = false;

    Bypass()
    {
        bypass.onChange = [this] (bool on) {
            ++changes;
            lastOn = on;
        };
        bypass.setBounds (0, 0, 200, 44);
    }

    void setParameter (bool on)
    {
        parameter.setValueNotifyingHost (on ? 1.0f : 0.0f);
        // The attachment moves the button on the message thread.
        harness::settle (20);
    }
};

int labelWidth()
{
    return staple::textWidth (staple::font (staple::tokens::size::fs3, staple::Weight::medium), "Bypassed");
}

} // namespace

TEST_CASE ("The footer's Global Bypass is a power button titled by its parameter, at its left, the footer's height")
{
    Bypass b;
    auto& button = b.bypass.button();
    CHECK (button.getTitle() == "Global Bypass");
    CHECK (button.getIcon() == staple::Icon::power);
    CHECK (button.getTooltip() == "Global Bypass (Cmd/Ctrl+B)");
    CHECK (button.getBounds() == juce::Rectangle<int> (0, 8, 28, 28));
    CHECK (button.isVisible());
}

TEST_CASE ("The footer's Global Bypass button switches the parameter, and shows Bypassed beside it while on")
{
    Bypass b;
    CHECK (b.bypass.getIdealWidth() == plugkit::ui::FooterBypass::buttonSize);
    CHECK_FALSE (b.bypass.isBypassedLabelShown());

    // As a click on it does (a test window gets no clicks: CODING_STANDARDS.md, "Editor behaviour").
    b.bypass.button().setToggleState (true, juce::sendNotificationSync);
    harness::settle (20);
    CHECK (b.parameter.getValue() > 0.5f);
    CHECK (b.bypass.isBypassedLabelShown());
    CHECK (b.bypass.button().isOff());
    CHECK (b.bypass.getIdealWidth() == plugkit::ui::FooterBypass::buttonSize + 8 + labelWidth());
    CHECK (b.changes == 1);
    CHECK (b.lastOn);

    b.bypass.button().setToggleState (false, juce::sendNotificationSync);
    harness::settle (20);
    CHECK (b.parameter.getValue() < 0.5f);
    CHECK_FALSE (b.bypass.isBypassedLabelShown());
    CHECK (b.bypass.getIdealWidth() == plugkit::ui::FooterBypass::buttonSize);
    CHECK (b.changes == 2);
    CHECK_FALSE (b.lastOn);
}

TEST_CASE ("The footer's Global Bypass follows the parameter as the host or Cmd-B sets it")
{
    Bypass b;
    b.setParameter (true);
    CHECK (b.bypass.button().getToggleState());
    CHECK (b.bypass.isBypassedLabelShown());
    CHECK (b.changes == 1);
    // Set again to on: no change, so no second layout.
    b.setParameter (true);
    CHECK (b.changes == 1);
    b.setParameter (false);
    CHECK_FALSE (b.bypass.isBypassedLabelShown());
    CHECK (b.changes == 2);
}
