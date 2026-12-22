#include "Parameters.h"

namespace @NAME@::parameters
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    const auto& range = parameterRanges::outputGain;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { outputGainId, 1 },
        "Output Gain",
        juce::NormalisableRange<float> { static_cast<float> (range.low), static_cast<float> (range.high) },
        0.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 2); })
            .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { globalBypassId, 1 }, "Global Bypass", false));
    // Preserve the original trim's ±24 dB range, host index and ID.
    plugkit::ui::OutputParameterIds extra;
    extra.outputGain = {};
    plugkit::ui::addInputParameters (layout);
    plugkit::ui::addMixParameter (layout);
    plugkit::ui::addOutputParameters (layout, extra, 2);
    return layout;
}

SettingsReader::SettingsReader (juce::AudioProcessorValueTreeState& parameters)
    : inputGain (parameters.getRawParameterValue (inputGainId)),
      inputPan (parameters.getRawParameterValue (inputPanId)),
      mix (parameters.getRawParameterValue (mixId)),
      output (parameters),
      globalBypass (parameters.getRawParameterValue (globalBypassId))
{
}

Settings SettingsReader::read() const
{
    return { .inputGainDb = inputGain->load(),
             .inputPan = inputPan->load() / 100.0,
             .mix = mix->load() / 100.0,
             .output = output.read(),
             .autoGain = output.autoGain(),
             .globalBypass = globalBypass->load() >= 0.5f };
}

} // namespace @NAME@::parameters
