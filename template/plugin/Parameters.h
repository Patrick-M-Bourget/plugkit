#pragma once

// @NAME@'s host parameters: their IDs, which are permanent once released (hosts save sessions and automation by
// them), their layout, and the Engine's Settings read from them on the audio thread.

#include "@NAME@/Settings.h"
#include "plugkit/ui/OutputParameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace @NAME@::parameters
{

inline constexpr const char* inputGainId = "input_gain";
inline constexpr const char* inputPanId = "input_pan";
inline constexpr const char* mixId = "mix";
inline constexpr const char* outputGainId = "output_gain";
// plugkit's: in no Preset or A/B side, and toggled by Cmd-B (plugkit/ui/PresetSettings.h).
inline constexpr const char* globalBypassId = "global_bypass";

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Reads the Engine's Settings from the host parameters: lock-free, so the audio thread reads it once per block.
class SettingsReader
{
public:
    explicit SettingsReader (juce::AudioProcessorValueTreeState& parameters);
    Settings read() const;

private:
    std::atomic<float>* inputGain;
    std::atomic<float>* inputPan;
    std::atomic<float>* mix;
    plugkit::ui::OutputParameterReader output;
    std::atomic<float>* globalBypass;
};

} // namespace @NAME@::parameters
