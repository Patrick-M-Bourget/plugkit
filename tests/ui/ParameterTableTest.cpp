// New in plugkit, with the Parameter Table (plugkit#92): each travel against the values comp1's, gate1's and
// limiter1's own copies gave, the host parameters each kind of row makes, a table added in order, and the text
// round-trip check.

#include "plugkit/ui/ParameterTable.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace table = plugkit::ui::parameterTable;

namespace
{

// A processor holding a table's parameters, as a plugin's does.
class TableProcessor final : public juce::AudioProcessor
{
public:
    explicit TableProcessor (const std::vector<table::Row>& rows) : state (*this, nullptr, "STATE", layoutOf (rows)) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layoutOf (const std::vector<table::Row>& rows)
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        table::addTo (layout, rows);
        return layout;
    }

    const juce::String getName() const override { return "Table"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

struct Range
{
    double low, high;
};

} // namespace

TEST_CASE ("The Parameter Table's travels: linear, log, stepped, skewed and square root, each exact at its ends and through save and reload")
{
    const auto lin = table::linear (Range { -60.0, 0.0 });
    CHECK_THAT (lin.convertFrom0to1 (0.5f), WithinAbs (-30.0, 1.0e-6));

    // Log: halfway is the geometric mean; each doubling the same travel.
    const auto log = table::logarithmic (Range { 20.0, 20000.0 });
    CHECK_THAT (log.convertFrom0to1 (0.5f), WithinRel (std::sqrt (20.0 * 20000.0), 1.0e-5));
    CHECK_THAT (log.convertTo0to1 (40.0f) - log.convertTo0to1 (20.0f), WithinAbs (log.convertTo0to1 (2000.0f) - log.convertTo0to1 (1000.0f), 1.0e-6));
    CHECK (juce::exactlyEqual (log.convertFrom0to1 (0.0f), 20.0f));
    CHECK (juce::exactlyEqual (log.convertFrom0to1 (1.0f), 20000.0f));

    // Stepped: snapped to whole steps from the low end.
    const auto step = table::stepped (Range { 6.0, 48.0 }, 6.0);
    CHECK (juce::exactlyEqual (step.snapToLegalValue (20.0f), 18.0f));

    // Skewed: the centre halfway.
    const auto skew = table::skewed (Range { 0.0, 500.0 }, 50.0);
    CHECK_THAT (skew.convertFrom0to1 (0.5f), WithinAbs (50.0, 1.0e-3));

    // Square root: halfway at a quarter of the span from 0.
    const auto root = table::squareRoot (Range { 0.0, 100.0 });
    CHECK_THAT (root.convertFrom0to1 (0.5f), WithinAbs (25.0, 1.0e-4));

    // A value a host sets comes back the same after save and reload, through the travels whose maths runs in double
    // (skewed is JUCE's own skew, in float, as the plugins' copies were).
    int index = 0;
    for (const auto& r : { log, root, lin })
    {
        for (int i = 0; i <= 32; ++i)
        {
            const float normalised = static_cast<float> (i) / 32.0f;
            const float value = r.convertFrom0to1 (normalised);
            INFO ("travel " << index << " at " << normalised << ": " << value);
            CHECK (juce::exactlyEqual (r.convertFrom0to1 (r.convertTo0to1 (value)), value));
        }
        ++index;
    }
}

TEST_CASE ("A Parameter Table's rows make the host parameters they describe, in the table's order")
{
    TableProcessor processor ({
        table::Float { "attack", "Attack", table::logarithmic (0.01, 300.0), 10.0, table::fixedText (3, "ms") },
        table::Bool { "auto_release", "Auto Release", true },
        table::Choice { "oversampling", "Oversampling", { "1x", "2x", "4x" }, 1, false },
        table::Choice { "slope", "Slope", { "12", "24" }, 0, true, "dB/oct" },
    });
    const auto& parameters = processor.getParameters();
    REQUIRE (parameters.size() == 4);

    auto* attack = dynamic_cast<juce::AudioParameterFloat*> (parameters[0]);
    REQUIRE (attack != nullptr);
    CHECK (attack->getParameterID() == "attack");
    CHECK (attack->getVersionHint() == 1);
    CHECK (attack->getName (100) == "Attack");
    CHECK (attack->getLabel() == "ms");
    CHECK_THAT (attack->get(), WithinRel (10.0, 1.0e-6));
    CHECK (attack->getCurrentValueAsText() == "10.000");
    CHECK_THAT (static_cast<juce::AudioProcessorParameter*> (attack)->getValueForText ("2.5"), WithinAbs (attack->convertTo0to1 (2.5f), 1.0e-6));

    auto* autoRelease = dynamic_cast<juce::AudioParameterBool*> (parameters[1]);
    REQUIRE (autoRelease != nullptr);
    CHECK (autoRelease->get());
    CHECK (autoRelease->isAutomatable());

    auto* oversampling = dynamic_cast<juce::AudioParameterChoice*> (parameters[2]);
    REQUIRE (oversampling != nullptr);
    CHECK (oversampling->getIndex() == 1);
    CHECK_FALSE (oversampling->isAutomatable());
    CHECK (oversampling->choices == juce::StringArray { "1x", "2x", "4x" });

    auto* slope = dynamic_cast<juce::AudioParameterChoice*> (parameters[3]);
    REQUIRE (slope != nullptr);
    CHECK (slope->getLabel() == "dB/oct");
}

TEST_CASE ("The text round-trip check passes a table written with fixed text and names a parameter whose text doesn't read back")
{
    // Reads back ten times too large.
    auto broken = juce::AudioParameterFloatAttributes()
                      .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
                      .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue() * 10.0f; });
    TableProcessor good ({
        table::Float { "gain", "Gain", table::linear (-30.0, 30.0), 0.0, table::fixedText (2, "dB") },
        table::Float { "frequency", "Frequency", table::logarithmic (20.0, 20000.0), 1000.0, table::fixedText (1, "Hz") },
        table::Float { "hold", "Hold", table::skewed (0.0, 500.0, 50.0), 0.0, table::fixedText (1, "ms") },
        table::Bool { "on", "On", false },
        table::Choice { "mode", "Mode", { "A", "B", "C" }, 0 },
    });
    CHECK (table::textRoundTripFailures (good.getParameters()).isEmpty());

    TableProcessor bad ({ table::Float { "drive", "Drive", table::linear (0.0, 24.0), 0.0, broken } });
    const auto failures = table::textRoundTripFailures (bad.getParameters());
    REQUIRE (failures.size() == 1);
    CHECK (failures[0].startsWith ("Drive at "));
}

TEST_CASE ("Parameter Table: square root from above 0, fixed text read back from its number, and each row's version and flags")
{
    // Square root from above 0: the short end gets most of the travel.
    const auto root = table::squareRoot (1.0, 100.0);
    CHECK (juce::exactlyEqual (root.convertFrom0to1 (0.5f), 30.25f));
    CHECK (juce::exactlyEqual (root.convertTo0to1 (30.25f), 0.5f));
    CHECK (juce::exactlyEqual (root.convertFrom0to1 (0.0f), 1.0f));
    CHECK (juce::exactlyEqual (root.convertFrom0to1 (1.0f), 100.0f));

    TableProcessor processor ({
        table::Float { "f", "F", table::linear (20.0, 200.0), 100.0, table::fixedText (0, "Hz") },
        table::Float { "g", "G", table::linear (-24.0, 24.0), 0.0, table::fixedText (2, "dB") },
        table::Bool { "b", "B", false, false },
        table::Choice { "c", "C", { "x", "y", "z" }, 2 },
    });
    const auto& parameters = processor.getParameters();
    REQUIRE (parameters.size() == 4);

    auto* f = dynamic_cast<juce::AudioParameterFloat*> (parameters[0]);
    REQUIRE (f != nullptr);
    CHECK (f->getCurrentValueAsText() == "100");
    CHECK (f->getVersionHint() == 1);

    auto* g = dynamic_cast<juce::AudioParameterFloat*> (parameters[1]);
    REQUIRE (g != nullptr);
    CHECK_THAT (static_cast<juce::AudioProcessorParameter*> (g)->getValueForText ("-12.50 dB"), WithinAbs (g->convertTo0to1 (-12.5f), 1.0e-6));
    CHECK_THAT (static_cast<juce::AudioProcessorParameter*> (g)->getValueForText ("2.5 dB"), WithinAbs (g->convertTo0to1 (2.5f), 1.0e-6));
    CHECK (g->getVersionHint() == 1);

    auto* b = dynamic_cast<juce::AudioParameterBool*> (parameters[2]);
    REQUIRE (b != nullptr);
    CHECK_FALSE (b->get());
    CHECK_FALSE (b->isAutomatable());
    CHECK (b->getVersionHint() == 1);

    auto* c = dynamic_cast<juce::AudioParameterChoice*> (parameters[3]);
    REQUIRE (c != nullptr);
    CHECK (c->getIndex() == 2);
    CHECK (c->getLabel().isEmpty());
    CHECK (c->getVersionHint() == 1);
    CHECK (c->isAutomatable());

    // A table with no rows makes no parameters.
    TableProcessor empty ({});
    CHECK (empty.getParameters().isEmpty());
}

TEST_CASE ("Parameter Table: the round-trip check tries only its steps, and names each failing parameter once, in table order")
{
    // Reads back ten times too large.
    auto broken = juce::AudioParameterFloatAttributes ()
                      .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); })
                      .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue() * 10.0f; });
    TableProcessor processor ({
        table::Float { "drive", "Drive", table::linear (0.0, 24.0), 0.0, broken },
        table::Float { "gain", "Gain", table::linear (-30.0, 30.0), 0.0, table::fixedText (2, "dB") },
        table::Float { "trim", "Trim", table::linear (0.0, 24.0), 0.0, broken },
    });
    CHECK (table::textRoundTripFailures (processor.getParameters(), 4) == juce::StringArray {
        "Drive at 0.2500: \"6.0\" read back as \"24.0\"",
        "Trim at 0.2500: \"6.0\" read back as \"24.0\"",
    });
    // At the two ends the broken text reads back to the same text.
    CHECK (table::textRoundTripFailures (processor.getParameters(), 1).isEmpty());
}

TEST_CASE ("Parameter Table: a filter frequency's text is whole Hz, Off at the end that switches it off, and Off reads back there")
{
    TableProcessor processor ({
        table::Float { "low_cut", "Low Cut", table::logarithmic (20.0, 2000.0), 20.0, table::hertzOrOffText (20.0f) },
    });
    auto* cut = dynamic_cast<juce::AudioParameterFloat*> (processor.getParameters()[0]);
    REQUIRE (cut != nullptr);
    CHECK (cut->getLabel() == "Hz");
    CHECK (cut->getCurrentValueAsText() == "Off");
    CHECK (static_cast<juce::AudioProcessorParameter*> (cut)->getText (cut->convertTo0to1 (120.4f), 100) == "120");
    auto* asParameter = static_cast<juce::AudioProcessorParameter*> (cut);
    CHECK_THAT (asParameter->getValueForText ("off"), WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (asParameter->getValueForText (" OFF "), WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (asParameter->getValueForText ("200"), WithinAbs (cut->convertTo0to1 (200.0f), 1.0e-6));
    CHECK (table::textRoundTripFailures (processor.getParameters()).isEmpty());
}

TEST_CASE ("Parameter Table: the readers give a raw value as Settings hold it: on from half up, a choice held to its list, a share of a percent")
{
    std::atomic<float> value { 0.49f };
    CHECK_FALSE (table::isOn (&value));
    value = 0.5f;
    CHECK (table::isOn (&value));

    constexpr std::array<char, 3> choices { 'a', 'b', 'c' };
    value = 1.4f;
    CHECK (table::indexOf (&value) == 1);
    CHECK (table::choiceOf (&value, choices) == 'b');
    value = 7.0f;
    CHECK (table::choiceOf (&value, choices) == 'c');
    value = -2.0f;
    CHECK (table::choiceOf (&value, choices) == 'a');

    CHECK (table::choiceNames (std::array { 1, 2 }, +[] (int n) { return n == 1 ? "One" : "Two"; }) == juce::StringArray { "One", "Two" });

    value = 37.5f;
    CHECK (table::plainOf (&value) == 37.5);
    CHECK (table::shareOfPercent (&value) == 0.375);
}

TEST_CASE ("Compressor ratio travel reaches infinity and accepts its displayed value")
{
    const auto range = table::compressorRatioRange();
    CHECK (juce::approximatelyEqual (range.convertFrom0to1 (0.0f), 1.0f));
    CHECK (juce::approximatelyEqual (range.convertFrom0to1 (0.25f), 2.0f));
    CHECK (juce::approximatelyEqual (range.convertTo0to1 (4.0f), 0.5625f));
    CHECK (std::isinf (range.convertFrom0to1 (1.0f)));
    juce::AudioParameterFloat control (juce::ParameterID { "ratio", 1 }, "Ratio", range, 4.0f, table::compressorRatioText());
    const juce::AudioProcessorParameter& ratio = control;
    CHECK (juce::approximatelyEqual (ratio.getValueForText ("inf"), 1.0f));
    CHECK (juce::approximatelyEqual (ratio.getValueForText (ratio.getText (1.0f, 16)), 1.0f));
}
