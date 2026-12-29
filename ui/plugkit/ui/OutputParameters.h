#pragma once

// New in plugkit, lifted from eq1's plugin/Parameters.h and plugin/Parameters.cpp (eq1 at 9f171ae): the Output
// section's five host parameters (Auto Gain, Output Gain, Output Pan, Pan Mode and Phase Invert) with eq1's IDs,
// ranges, Output Gain's skew (outputGainRange), texts and Pan Mode's names, added to a plugin's layout by one call
// (addOutputParameters) and read into plugkit's OutputSettings by one reader (OutputParameterReader), where eq1 writes
// them into its createLayout and its OutputValues. Listed in eq1#231.

#include "plugkit/OutputStage.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace plugkit::ui
{

// The Output section's parameter IDs: eq1's. Hosts store them in sessions and automation, so they never change; a
// plugin passes its own only if it already shipped others. An empty autoGain is a plugin without Auto Gain
// (withoutAutoGain()): addOutputParameters adds no Auto Gain parameter,
// OutputParameterReader reads it as off, and the output popover has no Auto Gain toggle. An empty outputGain skips gain creation for a product with its own range.
struct OutputParameterIds
{
    juce::String autoGain { "auto_gain" };
    juce::String outputGain { "output_gain" };
    juce::String outputPan { "output_pan" };
    juce::String panMode { "pan_mode" };
    juce::String phaseInvert { "phase_invert" };

    // eq1's IDs, without Auto Gain.
    static OutputParameterIds withoutAutoGain()
    {
        OutputParameterIds ids;
        ids.autoGain = {};
        return ids;
    }
    bool hasAutoGain() const { return autoGain.isNotEmpty(); }
};

// Append after existing parameters so older automation keeps its indices.
void addInputParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout, int versionHint = 2);
void addMixParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout, int versionHint = 2);

// Output Gain's bottom, in dB: silence, shown as -inf (outputRanges::gainLowDb).
inline constexpr float outputGainSilentDb = static_cast<float> (outputRanges::gainLowDb);

// Output Gain's range: -inf (its silent bottom) to +36 dB, skewed so 0 dB sits at the centre, and anything within
// about 20 float steps of the centre exactly 0 dB, so the default passes audio through bit for bit.
juce::NormalisableRange<float> outputGainRange();

// The Pan Mode choices, "L/R" and "M/S", in the order of PanMode; frozen, as hosts store the choice as a normalised
// value.
const juce::StringArray& panModeNames();

// Adds the Output section's parameters to layout, in eq1's order: Auto Gain (off; none without its ID), Output Gain (0 dB, "dB", to 2
// decimals, "-inf" at its bottom), Output Pan (-100 to 100 %, centred, to 1 decimal), Pan Mode (L/R) and Phase Invert
// (off). Each takes versionHint, as JUCE's ParameterID does: 1 in eq1.
void addOutputParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const OutputParameterIds& ids = {},
                          int versionHint = 1);

// The Output section's parameters as OutputSettings, each resolved once: reads from any thread, the audio thread's
// once a block included, with no allocation or lock. The parameters must be in state (addOutputParameters).
class OutputParameterReader
{
public:
    explicit OutputParameterReader (juce::AudioProcessorValueTreeState& state, const OutputParameterIds& ids = {});

    // Output Gain in dB (-infinity at its silent bottom), Output Pan -1 to 1, Pan Mode and Phase Invert.
    OutputSettings read() const;
    // Whether Auto Gain is on: the plugin then hands the Output stage its Auto Gain as the extra gain. Always off for a
    // plugin without Auto Gain (OutputParameterIds::withoutAutoGain()).
    bool autoGain() const;

private:
    std::atomic<float>* autoGainValue;
    std::atomic<float>* outputGain;
    std::atomic<float>* outputPan;
    std::atomic<float>* panMode;
    std::atomic<float>* phaseInvert;
};

} // namespace plugkit::ui
