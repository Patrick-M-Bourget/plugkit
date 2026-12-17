#include "NativeEditors.h"
#include "delay1/plugin/PluginProcessor.h"

namespace gallery
{
std::unique_ptr<juce::AudioProcessor> make_delay1 (juce::File folder)
{
    return std::make_unique<delay1::PluginProcessor> (folder.getChildFile ("settings.xml"), folder.getChildFile ("Presets"));
}

// Freeze is momentary editor state, outside the processor parameter tree.
bool delayFrozen (juce::AudioProcessor& processor)
{
    return static_cast<delay1::PluginProcessor&> (processor).freezeOn();
}

void setDelayFrozen (juce::AudioProcessor& processor, bool on)
{
    static_cast<delay1::PluginProcessor&> (processor).setFreeze (on);
}
} // namespace gallery
