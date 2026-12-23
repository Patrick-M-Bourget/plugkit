#include "EqBands.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
#include "plugkit/ui/WetGateBinding.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/eq/DynamicsSection.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Detector controls follow a band switch and release held audition on close")
{
    namespace eq = plugkit::ui::eq;
    juce::ScopedJuceInitialiser_GUI gui;
    auto layout = eqtest::BandsProcessor::layout();
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "global_bypass", 1 }, "Global Bypass", false));
    for (int slot : { 2, 3 })
    {
        const auto id = [slot] (const char* field) { return juce::ParameterID { eqtest::bandId (slot, field), 1 }; };
        layout.add (std::make_unique<juce::AudioParameterBool> (id ("threshold_auto"), "Auto", false),
                    std::make_unique<juce::AudioParameterBool> (id ("detection_source"), "Source", false),
                    std::make_unique<juce::AudioParameterBool> (id ("detection_range"), "Free", true),
                    std::make_unique<juce::AudioParameterFloat> (id ("attack"), "Attack", 0.0f, 100.0f, 30.0f),
                    std::make_unique<juce::AudioParameterFloat> (id ("release"), "Release", 0.0f, 100.0f, 60.0f),
                    std::make_unique<juce::AudioParameterFloat> (id ("detection_low"), "Low", 20.0f, 20000.0f, 100.0f),
                    std::make_unique<juce::AudioParameterFloat> (id ("detection_high"), "High", 20.0f, 20000.0f, 2000.0f));
    }
    eqtest::BandsProcessor processor (std::move (layout));
    plugkit::ui::EditHistory history (processor);
    eq::BandParameters bands (processor.state, eqtest::slots, eqtest::bandId);
    int listening = 0;
    auto section = std::make_unique<eq::DynamicsSection> (bands, history,
        eq::DynamicsSection::Detector { {}, [&] (int slot) { listening = slot; } });
    section->show (2);
    auto* button = harness::findChild<juce::Button> (*section, [] (juce::Button& b) { return b.getTitle() == "Band 2 Detection Audition"; });
    REQUIRE (button != nullptr);
    button->setState (juce::Button::buttonDown);
    CHECK (listening == 2);
    section->show (3);
    CHECK (listening == 0);
    CHECK (button->getTitle() == "Band 3 Detection Audition");
    CHECK_FALSE (button->isDown());
    auto* panel = harness::findChild<staple::SlideOutPanel> (*section);
    REQUIRE (panel != nullptr);
    panel->firstKnob().setValue (80, juce::sendNotificationSync);
    CHECK (juce::roundToInt (bands.value (3, "attack", -1)) == 80);
    CHECK (juce::roundToInt (bands.value (2, "attack", -1)) == 30);
    button->setState (juce::Button::buttonNormal);
    button->setState (juce::Button::buttonDown);
    CHECK (listening == 3);
    auto* bypass = bands.find (3, eq::field::dynamicsBypass);
    REQUIRE (bypass != nullptr);
    bypass->setValueNotifyingHost (1.0f);
    CHECK (listening == 0);
    CHECK_FALSE (button->isEnabled());
    bypass->setValueNotifyingHost (0.0f);
    button->setState (juce::Button::buttonNormal);
    button->setState (juce::Button::buttonDown);
    CHECK (listening == 3);
    auto* global = processor.state.getParameter ("global_bypass");
    REQUIRE (global != nullptr);
    global->setValueNotifyingHost (1.0f);
    CHECK (listening == 0);
    CHECK_FALSE (button->isEnabled());
    CHECK_FALSE (button->isDown());
    CHECK (panel->firstKnob().isEnabled());
    global->setValueNotifyingHost (0.0f);
    CHECK (button->isEnabled());
    CHECK (listening == 0);
    button->setState (juce::Button::buttonDown);
    CHECK (listening == 3);
    section.reset();
    CHECK (listening == 0);
}

TEST_CASE ("The wet gate binding shows Gate off, Auto or the Threshold, enables controls by Gate and Auto, and its section bypass restores in one undo step")
{
    namespace valueText = plugkit::ui::valueText;
    juce::ScopedJuceInitialiser_GUI gui;
    using Catch::Matchers::WithinAbs;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate", 1 }, "Gate", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "threshold", 1 }, "Threshold", -60.0f, 0.0f, -40.0f));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "release", 1 }, "Release", 1.0f, 1000.0f, 100.0f));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_auto", 1 }, "Auto Gate", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_bypass", 1 }, "Gate Bypass", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duck", 1 }, "Duck", 0.0f, 100.0f, 30.0f));
    eqtest::BandsProcessor processor (std::move (layout));
    plugkit::ui::EditHistory history (processor);
    auto* gate = processor.state.getParameter ("gate");
    auto* threshold = processor.state.getParameter ("threshold");
    auto* release = processor.state.getParameter ("release");
    auto* gateAuto = processor.state.getParameter ("gate_auto");
    auto* bypass = processor.state.getParameter ("gate_bypass");
    auto* duckParameter = processor.state.getParameter ("duck");
    REQUIRE (gate != nullptr);
    REQUIRE (threshold != nullptr);
    REQUIRE (release != nullptr);
    REQUIRE (gateAuto != nullptr);
    REQUIRE (bypass != nullptr);
    REQUIRE (duckParameter != nullptr);
    const auto set = [] (juce::RangedAudioParameter& p, float x) { p.setValueNotifyingHost (p.convertTo0to1 (x)); };
    staple::SlideOutPanel card (-60, 0, "Gate Release", "RELEASE", "", "");
    card.setKnobs (staple::SlideOutPanel::Knobs::oneWithRing);
    staple::IconButton power ("Gate", staple::Icon::power);
    // A separate knob for the duck ring: in oneWithRing the card's second knob is hidden.
    staple::Knob duckKnob (40.0f);
    staple::ParameterRing duck (duckKnob, *duckParameter);
    std::unique_ptr<plugkit::ui::WetGateBinding> binding (new plugkit::ui::WetGateBinding (card, power,
        { *gate, *threshold, *release, nullptr, gateAuto }, history));
    auto* status = harness::findChild<juce::Label> (card, [] (juce::Label& label) { return label.getText() == "Gate off"; });
    REQUIRE (status != nullptr);
    auto* autoButton = harness::findChild<staple::IconButton> (card, [] (staple::IconButton& button) { return button.getTitle() == "Auto Gate"; });
    REQUIRE (autoButton != nullptr);
    // Gate off: the status, the fader, the first knob and the Auto button are all disabled.
    CHECK (status->getText() == "Gate off");
    CHECK_FALSE (card.threshold().isEnabled());
    CHECK_FALSE (card.firstKnob().isEnabled());
    CHECK_FALSE (autoButton->isEnabled());
    // Gate on: the status is the threshold, and the controls are enabled.
    set (*gate, 1.0f);
    CHECK (status->getText() == valueText::signedDb (-40.0));
    CHECK (card.threshold().isEnabled());
    CHECK (card.firstKnob().isEnabled());
    CHECK (autoButton->isEnabled());
    CHECK (power.getToggleState());
    // The threshold moves the status.
    set (*threshold, -12.5f);
    CHECK (status->getText() == valueText::signedDb (-12.5));
    // The first knob is the release and it writes the parameter.
    card.firstKnob().setValue (250, juce::sendNotificationSync);
    CHECK_THAT (release->convertFrom0to1 (release->getValue()), WithinAbs (250.0, 0.01));
    // Auto on: the status reads Auto, the controls are disabled, the Auto button stays enabled.
    set (*gateAuto, 1.0f);
    CHECK (status->getText() == "Auto");
    CHECK_FALSE (card.threshold().isEnabled());
    CHECK_FALSE (card.firstKnob().isEnabled());
    CHECK (autoButton->isEnabled());
    // Gate off with Auto still on: Gate off wins, and the Auto button is disabled. Turn Gate on and Auto off again.
    set (*gate, 0.0f);
    CHECK (status->getText() == "Gate off");
    CHECK_FALSE (autoButton->isEnabled());
    set (*gate, 1.0f);
    set (*gateAuto, 0.0f);
    // The section bypass: suspended means a restore, which is one undo step.
    binding->bindSectionBypass (*bypass, duck, *duckParameter);
    set (*bypass, 1.0f);
    CHECK (status->getText() == "Restore");
    CHECK (power.getTitle() == "Restore Duck and Gate");
    CHECK_FALSE (power.getToggleState());
    CHECK_FALSE (duck.isEnabled());
    CHECK_FALSE (card.threshold().isEnabled());
    const int steps = history.undoSteps();
    power.setToggleState (true, juce::sendNotificationSync);
    CHECK (bypass->getValue() < 0.5f);
    CHECK (gate->getValue() >= 0.5f);
    CHECK (history.undoSteps() == steps + 1);
    CHECK (power.getTitle() == "Gate");
    CHECK (duck.isEnabled());
    CHECK (status->getText() == valueText::signedDb (-12.5));
    // Undo restores the bypass and its restore state; then a manual Gate-off press keeps the bypass at 0.
    history.undo();
    CHECK (bypass->getValue() >= 0.5f);
    CHECK (status->getText() == "Restore");
    set (*bypass, 0.0f);
    power.setToggleState (false, juce::sendNotificationSync);
    CHECK (gate->getValue() < 0.5f);
    CHECK (status->getText() == "Gate off");
    CHECK (bypass->getValue() < 0.5f);
    binding.reset();
}
