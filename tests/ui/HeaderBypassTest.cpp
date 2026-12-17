// New in plugkit: the header's Global Bypass (HeaderBypass.h), lifted from eq1's FooterBar.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/HeaderBypass.h"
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
    plugkit::ui::HeaderBypass bypass { processor.parameterState(), plugkit::test::TestProcessor::globalBypassId };
    Bypass()
    {
        bypass.setBounds (0, 0, 200, 44);
    }

    void setParameter (bool on)
    {
        parameter.setValueNotifyingHost (on ? 1.0f : 0.0f);
        // The attachment moves the button on the message thread.
        harness::settle (20);
    }
};

} // namespace

TEST_CASE ("The header's Global Bypass is a power button titled by its parameter, at its right edge")
{
    Bypass b;
    auto& button = b.bypass.button();
    CHECK (button.getTitle() == "Global Bypass");
    CHECK (button.getIcon() == staple::Icon::power);
    CHECK (button.getTooltip() == "Global Bypass (Cmd/Ctrl+B)");
    CHECK (button.getBounds() == juce::Rectangle<int> (172, 8, 28, 28));
    CHECK (button.isVisible());
}

TEST_CASE ("The header's Global Bypass button switches the parameter, without moving")
{
    Bypass b;
    CHECK_FALSE (b.bypass.isBypassed());

    // As a click on it does (a test window gets no clicks: CODING_STANDARDS.md, "Editor behaviour").
    b.bypass.button().setToggleState (true, juce::sendNotificationSync);
    harness::settle (20);
    CHECK (b.parameter.getValue() > 0.5f);
    CHECK (b.bypass.isBypassed());
    CHECK (b.bypass.button().isOff());
    CHECK (b.bypass.button().getX() == 172);

    b.bypass.button().setToggleState (false, juce::sendNotificationSync);
    harness::settle (20);
    CHECK (b.parameter.getValue() < 0.5f);
    CHECK_FALSE (b.bypass.isBypassed());
}

TEST_CASE ("The header's Global Bypass follows the parameter as the host or Cmd-B sets it")
{
    Bypass b;
    b.setParameter (true);
    CHECK (b.bypass.button().getToggleState());
    CHECK (b.bypass.isBypassed());
    // Set again to on: no change, so no second layout.
    b.setParameter (true);
    b.setParameter (false);
    CHECK_FALSE (b.bypass.isBypassed());
}
