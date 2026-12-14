#pragma once

// New in plugkit for a knob's power toggle in its face (plugkit#369, after FabFilter Timeless 3's effect knobs).

#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace staple
{

// Ties a Knob's power toggle (Knob::setPowerToggle) to a bool parameter: a click on the face sets it, one gesture and
// one undo step each, and the face follows the host. It takes the toggle off the knob as it goes.
class PowerToggleAttachment final
{
public:
    PowerToggleAttachment (Knob& knob, juce::RangedAudioParameter& parameter);
    ~PowerToggleAttachment();

    bool isOn() const { return on; }

private:
    Knob& knob;
    juce::RangedAudioParameter& parameter;
    juce::ParameterAttachment attachment;
    bool on = false;
};

inline std::unique_ptr<PowerToggleAttachment> attachPowerToggle (Knob& knob, juce::RangedAudioParameter& parameter)
{
    return std::make_unique<PowerToggleAttachment> (knob, parameter);
}

} // namespace staple
