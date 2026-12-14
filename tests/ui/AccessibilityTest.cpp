// Copied from eq1's tests/plugin/AccessibilityTest.cpp (eq1 at dbb1127), its one case on the kit alone, "A Staple
// Knob described by its parameter reads, and shows in its tooltip, the name and the value with its unit", against
// plugkit's test processor in place of eq1's editor; listed in eq1#231.

#include "TestProcessor.h"
#include "plugkit/ui/Accessibility.h"
#include "plugkit/ui/staple/Accessibility.h"
#include "plugkit/ui/staple/controls/Knob.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <memory>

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

namespace
{
std::unique_ptr<juce::AudioParameterFloat> makeParameter (const juce::String& label, float min, float max,
                                                        std::function<juce::String (float)> text)
{
    return std::unique_ptr<juce::AudioParameterFloat> (new juce::AudioParameterFloat (
        juce::ParameterID { "parameter", 1 }, "Parameter", juce::NormalisableRange<float> (min, max), min,
        juce::AudioParameterFloatAttributes()
            .withLabel (label)
            .withStringFromValueFunction ([text] (float value, int) { return text (value); })));
}

juce::String spoken (const std::unique_ptr<juce::AudioParameterFloat>& parameter, float value)
{
    return plugkit::ui::accessibility::spokenValue (*parameter, parameter->convertTo0to1 (value));
}
} // namespace

TEST_CASE ("spokenValue reads Hz, dB, dB/oct and % as ValueText writes them, dB to the text's own decimals")
{
    const juce::String minus { juce::CharPointer_UTF8 ("\xe2\x88\x92") };

    auto hz = makeParameter ("Hz", 20.0f, 20000.0f, [] (float value) { return juce::String (value, 1); });
    CHECK (spoken (hz, 1000.0f) == "1.00 kHz");
    CHECK (spoken (hz, 85.0f) == "85 Hz");

    auto db = makeParameter ("dB", -60.0f, 12.0f, [] (float value) { return juce::String (value, 2); });
    CHECK (spoken (db, 3.5f) == "+3.50 dB");
    CHECK (spoken (db, 0.0f) == "0.00 dB");

    auto silent = makeParameter ("dB", -60.0f, 12.0f, [] (float value) {
        return value <= -60.0f ? juce::String ("-inf") : juce::String (value, 2);
    });
    CHECK (spoken (silent, -60.0f) == minus + "inf dB");

    auto wholeDb = makeParameter ("dB", -60.0f, 12.0f, [] (float value) { return juce::String (juce::roundToInt (value)); });
    CHECK (spoken (wholeDb, 6.0f) == "+6 dB");
    CHECK (spoken (wholeDb, -12.0f) == minus + "12 dB");

    auto slope = makeParameter ("dB/oct", 6.0f, 48.0f, [] (float value) { return juce::String (value, 1); });
    CHECK (spoken (slope, 24.0f) == "24 dB/oct");

    auto percent = makeParameter ("%", -100.0f, 100.0f, [] (float value) { return juce::String (juce::roundToInt (value)); });
    CHECK (spoken (percent, 40.0f) == "40%");
    CHECK (spoken (percent, -40.0f) == minus + "40%");
}

TEST_CASE ("spokenValue keeps words as words and any other unit after the parameter's own text")
{
    auto autoDb = makeParameter ("dB", -60.0f, 12.0f, [] (float value) {
        return value >= 12.0f ? juce::String ("Auto") : juce::String (value, 1);
    });
    CHECK (spoken (autoDb, 12.0f) == "Auto");

    auto st = makeParameter ("st", -12.0f, 12.0f, [] (float value) {
        return (value > 0.0f ? "+" : "") + juce::String (juce::roundToInt (value));
    });
    CHECK (spoken (st, 7.0f) == "+7 st");
    CHECK (spoken (st, -7.0f) == "-7 st");

    auto x = makeParameter ("x", -1.0f, 1.0f, [] (float) { return juce::String (".5"); });
    CHECK (spoken (x, 0.5f) == ".5 x");

    auto noLabel = makeParameter ("", 0.1f, 10.0f, [] (float value) { return juce::String (value, 3); });
    CHECK (spoken (noLabel, 0.707f) == "0.707");

    auto ms = makeParameter ("ms", 0.0f, 100.0f, [] (float value) { return " " + juce::String (juce::roundToInt (value)) + " "; });
    CHECK (spoken (ms, 3.0f) == "3 ms");

    auto empty = makeParameter ("dB", 0.0f, 100.0f, [] (float) { return juce::String (""); });
    CHECK (spoken (empty, 50.0f) == "");
}
