#include "EqBands.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/DetectionRangeBar.h"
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
