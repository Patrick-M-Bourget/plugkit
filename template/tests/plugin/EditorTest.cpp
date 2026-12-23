#include "Parameters.h"
#include "PluginEditor.h"
#include "TemporaryProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/HeaderBar.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using Editor = harness::OpenEditor<host::TemporaryProcessor>;

TEST_CASE ("The editor opens with the product's header, on stereo and on mono")
{
    Editor host;
    const auto channels = GENERATE (juce::AudioChannelSet::stereo(), juce::AudioChannelSet::mono());
    CAPTURE (channels.getDescription());
    host.editor.reset();
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (channels);
    layout.outputBuses.add (channels);
    REQUIRE (host.processor.setBusesLayout (layout));
    host.processor.prepareToPlay (48000.0, 512);
    host.editor.reset (host.processor.createEditor());
    host.editor->addToDesktop (0);
    host.editor->setVisible (true);

    auto* editor = dynamic_cast<@NAME@::PluginEditor*> (host.editor.get());
    REQUIRE (editor != nullptr);
    auto& footer = editor->footer();
    REQUIRE (footer.hasInput());
    CHECK (footer.inputReadout().getRight() < footer.outputReadout().getX());
    CHECK (footer.outputReadout().getRight() <= footer.uiScaleMenu().getX());
    CHECK (footer.getBottom() <= editor->helpStrip().getY());
    auto* header = harness::findChild<plugkit::ui::HeaderBar> (*host.editor);
    REQUIRE (header != nullptr);
    CHECK (header->wordmark() == "@PRODUCT@");
    for (const auto* title : { "Presets", "A/B Compare", "Undo", "Redo" })
    {
        CAPTURE (title);
        host.showing<juce::Component> (title);
    }
}

TEST_CASE ("The footer opens one tray at a time, with independent trim and Mix")
{
    Editor host;
    auto& footer = dynamic_cast<@NAME@::PluginEditor&> (*host.editor).footer();
    footer.inputReadout().onClick();
    REQUIRE (footer.inputPopover().isOpen());
    footer.inputPopover().inputGainKnob()->setValue (-6.0, juce::sendNotificationSync);
    CHECK (host.value (@NAME@::parameters::inputGainId) == -6.0f);
    footer.outputReadout().onClick();
    CHECK_FALSE (footer.inputPopover().isOpen());
    auto& panel = footer.outputPopover();
    REQUIRE (panel.isOpen());
    REQUIRE (panel.mixKnob() != nullptr);
    panel.mixKnob()->setValue (25.0, juce::sendNotificationSync);
    CHECK (host.value (@NAME@::parameters::mixId) == 25.0f);
    CHECK (host.value (@NAME@::parameters::outputGainId) == 0.0f);
}

TEST_CASE ("The Output readout reads Output Gain, and greys out under Global Bypass")
{
    Editor host;
    auto& editor = dynamic_cast<@NAME@::PluginEditor&> (*host.editor);
    auto& output = editor.footer().outputReadout();
    CHECK (output.getButtonText() == plugkit::ui::outputReadoutText (0.0));

    host.set (@NAME@::parameters::outputGainId, -6.0f);
    host.settleUntil ([&] { return output.getButtonText() == plugkit::ui::outputReadoutText (-6.0); });
    CHECK (output.getButtonText() == plugkit::ui::outputReadoutText (-6.0));
    CHECK_FALSE (output.isNotApplied());

    host.set (@NAME@::parameters::globalBypassId, 1.0f);
    host.settleUntil ([&] { return output.isNotApplied(); });
    CHECK (output.isNotApplied());
}

TEST_CASE ("The header ends with Global Bypass, fixed in both states")
{
    Editor host;
    auto& editor = dynamic_cast<@NAME@::PluginEditor&> (*host.editor);
    auto& bypass = editor.header().globalBypass();
    const auto right = editor.header().getWidth() - 6;
    CHECK (bypass.isShowing());
    CHECK (bypass.button().getTitle() == "Global Bypass");
    CHECK (editor.header().isParentOf (&bypass));
    CHECK (bypass.getRight() == right);
    CHECK_FALSE (bypass.isBypassed());

    host.set (@NAME@::parameters::globalBypassId, 1.0f);
    host.settleUntil ([&] { return bypass.isBypassed(); });
    CHECK (bypass.button().getToggleState());
    CHECK (bypass.getWidth() == bypass.buttonSize);
    CHECK (bypass.getRight() == right);
}

TEST_CASE ("Cmd-B toggles Global Bypass, as one undo step")
{
    Editor host;
    auto& editor = dynamic_cast<@NAME@::PluginEditor&> (*host.editor);
    const int steps = host.processor.session().editHistory().undoSteps();
    CHECK (editor.keyPressed (juce::KeyPress ('b', juce::ModifierKeys::commandModifier, 0)));
    CHECK (host.value (@NAME@::parameters::globalBypassId) == 1.0f);
    CHECK (host.processor.session().editHistory().undoSteps() == steps + 1);
    CHECK (editor.keyPressed (juce::KeyPress ('b', juce::ModifierKeys::commandModifier, 0)));
    CHECK (host.value (@NAME@::parameters::globalBypassId) == 0.0f);
}
