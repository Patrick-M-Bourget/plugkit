// New in plugkit, lifted from eq1's plugin/Parameters.cpp (eq1 at 9f171ae): its outputGainRange, the Output section's
// parameters from its createLayout, panModeNames, and OutputValues::readInto's reading of them; listed in eq1#231.

#include "OutputParameters.h"
#include "plugkit/InputStage.h"

#include <cmath>
#include <limits>

namespace plugkit::ui
{

namespace
{

// Fixed-precision text, so value -> text -> value -> text round-trips.
juce::AudioParameterFloatAttributes withText (int decimals, const juce::String& label)
{
    return juce::AudioParameterFloatAttributes()
        .withLabel (label)
        .withStringFromValueFunction ([decimals] (float value, int) { return juce::String (value, decimals); })
        .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); });
}

// Output Gain's text: to 2 decimals, -inf at its silent bottom. The parameter's own text, which hosts show and save
// (not ValueText's).
juce::AudioParameterFloatAttributes outputGainText()
{
    return juce::AudioParameterFloatAttributes()
        .withLabel ("dB")
        .withStringFromValueFunction ([] (float value, int) { return value <= outputGainSilentDb ? juce::String ("-inf") : juce::String (value, 2); })
        .withValueFromStringFunction ([] (const juce::String& text) {
            return text.trim().equalsIgnoreCase ("-inf") ? outputGainSilentDb : text.getFloatValue();
        });
}

bool isOn (const std::atomic<float>* parameter) { return parameter->load() >= 0.5f; }

std::atomic<float>* rawValue (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    auto* value = state.getRawParameterValue (id);
    jassert (value != nullptr); // the Output section's parameters are in the layout (addOutputParameters)
    return value;
}

} // namespace

juce::NormalisableRange<float> outputGainRange()
{
    // The skew's float maths misses 0 dB by a few float steps (the centre reads 1.4e-6 dB), so anything that close is
    // exactly 0 dB.
    constexpr float snapToZeroDb = 1.0e-4f; // about 20 float steps either side of the centre
    juce::NormalisableRange<float> skewed { static_cast<float> (outputRanges::gainLowDb), static_cast<float> (outputRanges::gainHighDb) };
    skewed.setSkewForCentre (0.0f);
    return { skewed.start,
             skewed.end,
             [skewed] (float, float, float normalised) {
                 const float value = skewed.convertFrom0to1 (normalised);
                 return std::abs (value) < snapToZeroDb ? 0.0f : value;
             },
             [skewed] (float, float, float value) { return juce::exactlyEqual (value, 0.0f) ? 0.5f : skewed.convertTo0to1 (value); } };
}

const juce::StringArray& panModeNames()
{
    static const juce::StringArray names { "L/R", "M/S" };
    return names;
}

void addInputParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout, int versionHint)
{
    using Float = juce::AudioParameterFloat;
    layout.add (std::make_unique<Float> (juce::ParameterID { "input_gain", versionHint }, "Input Gain",
                                        juce::NormalisableRange<float> { inputGainLowDb, inputGainHighDb }, 0.0f, withText (2, "dB")),
                std::make_unique<Float> (juce::ParameterID { "input_pan", versionHint }, "Input Pan",
                                        juce::NormalisableRange<float> { inputPanLowPercent, inputPanHighPercent }, 0.0f, withText (1, "%")));
}

void addMixParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout, int versionHint)
{
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", versionHint }, "Mix",
                                                            juce::NormalisableRange<float> { 0.0f, 100.0f }, 100.0f, withText (1, "%")));
}

void addOutputParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const OutputParameterIds& ids, int versionHint)
{
    // Output Gain has 0 dB at the centre and its bottom silent; Output Pan goes from left (or Mid) to right (or Side).
    if (ids.hasAutoGain())
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids.autoGain, versionHint }, "Auto Gain", false));
    // Leave outputGain empty here to keep a previously registered trim (Noise1's ±24 dB).
    // The reader still uses the actual gain ID to bind that original parameter.
    if (ids.outputGain.isNotEmpty())
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ids.outputGain, versionHint }, "Output Gain", outputGainRange(),
                                                                 0.0f, outputGainText()));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ids.outputPan, versionHint },
                                                             "Output Pan",
                                                             juce::NormalisableRange<float> { static_cast<float> (outputRanges::panLowPercent),
                                                                                              static_cast<float> (outputRanges::panHighPercent) },
                                                             0.0f,
                                                             withText (1, "%")),
                std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids.panMode, versionHint }, "Pan Mode", panModeNames(), 0),
                std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids.phaseInvert, versionHint }, "Phase Invert", false));
}

OutputParameterReader::OutputParameterReader (juce::AudioProcessorValueTreeState& state, const OutputParameterIds& ids)
    : autoGainValue (ids.hasAutoGain() ? rawValue (state, ids.autoGain) : nullptr), outputGain (rawValue (state, ids.outputGain)), outputPan (rawValue (state, ids.outputPan)),
      panMode (rawValue (state, ids.panMode)), phaseInvert (rawValue (state, ids.phaseInvert))
{
}

OutputSettings OutputParameterReader::read() const
{
    const float gainDb = outputGain->load();
    return { .gainDb = gainDb <= outputGainSilentDb ? -std::numeric_limits<double>::infinity() : static_cast<double> (gainDb),
             .pan = outputPan->load() / 100.0,
             .panMode = juce::roundToInt (panMode->load()) == 1 ? PanMode::MidSide : PanMode::LeftRight,
             .phaseInvert = isOn (phaseInvert) };
}

bool OutputParameterReader::autoGain() const { return autoGainValue != nullptr && isOn (autoGainValue); }

} // namespace plugkit::ui
