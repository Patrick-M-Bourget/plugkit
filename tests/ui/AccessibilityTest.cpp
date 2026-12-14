// Copied from eq1's tests/plugin/AccessibilityTest.cpp (eq1 at dbb1127), its one case on the kit alone, "A Staple
// Knob described by its parameter reads, and shows in its tooltip, the name and the value with its unit", against
// plugkit's test processor in place of eq1's editor; listed in eq1#231.

#include "TestProcessor.h"
#include "plugkit/ui/Accessibility.h"
#include "plugkit/ui/staple/Accessibility.h"
#include "plugkit/ui/staple/controls/Knob.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE ("A Staple Knob described by its parameter reads, and shows in its tooltip, the name and the value with its unit")
{
    juce::ScopedJuceInitialiser_GUI juce;
    plugkit::test::TestProcessor processor;
    auto& gain = *processor.parameterState().getParameter (plugkit::test::TestProcessor::gainId);
    staple::Knob knob (staple::tokens::knob::gain);
    juce::SliderParameterAttachment attachment (gain, knob);
    knob.describe (gain);
    juce::Component window;
    window.setBounds (0, 0, 200, 200);
    window.addAndMakeVisible (knob);
    knob.setBounds (10, 10, knob.getIdealSize(), knob.getIdealSize());
    window.addToDesktop (0);
    gain.setValueNotifyingHost (gain.convertTo0to1 (3.5f));

    auto* handler = knob.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getTitle() == "Gain");
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "+3.50 dB");
    CHECK (knob.tooltipTitle() == "Gain");
    CHECK (knob.tooltipValue() == "+3.50 dB");
}

TEST_CASE ("A parameter whose text starts with a true minus sign is read as a number, its unit after it")
{
    // comp1's Ceiling: its text written with ValueText's minus sign, its unit dBFS.
    const juce::String minus { juce::CharPointer_UTF8 ("\xe2\x88\x92") };
    juce::AudioParameterFloat ceiling (juce::ParameterID { "ceiling", 1 }, "Ceiling", juce::NormalisableRange<float> (-30.0f, 0.0f), 0.0f,
                                       juce::AudioParameterFloatAttributes()
                                           .withLabel ("dBFS")
                                           .withStringFromValueFunction ([minus] (float value, int) {
                                               const auto text = juce::String (std::abs (value), 2);
                                               return value < 0.0f ? minus + text : text;
                                           }));
    CHECK (plugkit::ui::accessibility::spokenValue (ceiling, ceiling.convertTo0to1 (-3.0f)) == minus + "3.00 dBFS");
    CHECK (plugkit::ui::accessibility::spokenValue (ceiling, ceiling.convertTo0to1 (0.0f)) == "0.00 dBFS");
}

TEST_CASE ("staple::accessibility::handler: role and title")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");

    auto button = staple::accessibility::handler (component, juce::AccessibilityRole::button, nullptr);
    CHECK (button->getRole() == juce::AccessibilityRole::button);
    CHECK (button->getTitle() == "Solo");

    auto group = staple::accessibility::handler (component, juce::AccessibilityRole::group, nullptr);
    CHECK (group->getRole() == juce::AccessibilityRole::group);
    CHECK (group->getTitle() == "Solo");
}

TEST_CASE ("staple::accessibility::handler: value is live")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");
    juce::String current = "On";

    auto handler = staple::accessibility::handler (component, juce::AccessibilityRole::button, [&current] { return current; });
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "On");
    current = "Off";
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "Off");
}

TEST_CASE ("staple::accessibility::handler: value is read-only")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");
    juce::String current = "On";

    auto handler = staple::accessibility::handler (component, juce::AccessibilityRole::button, [&current] { return current; });
    CHECK (handler->getValueInterface()->isReadOnly());
    handler->getValueInterface()->setValueAsString ("Off");
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "On");
    CHECK (current == "On");
}

TEST_CASE ("staple::accessibility::handler: no value interface when value is null")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");

    auto handler = staple::accessibility::handler (component, juce::AccessibilityRole::button, nullptr);
    CHECK (handler->getValueInterface() == nullptr);
}

TEST_CASE ("staple::accessibility::handler: press action invokes the callback once")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");
    int count = 0;

    auto handler = staple::accessibility::handler (component, juce::AccessibilityRole::button, nullptr, [&count] { ++count; });
    CHECK (handler->getActions().contains (juce::AccessibilityActionType::press));
    handler->getActions().invoke (juce::AccessibilityActionType::press);
    CHECK (count == 1);
}

TEST_CASE ("staple::accessibility::handler: no press action without a press function")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component component;
    component.setTitle ("Solo");

    auto handler = staple::accessibility::handler (component, juce::AccessibilityRole::button, nullptr);
    CHECK (! handler->getActions().contains (juce::AccessibilityActionType::press));
}
