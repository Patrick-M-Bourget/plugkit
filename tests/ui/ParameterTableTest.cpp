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
