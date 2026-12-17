#include "NativeEditors.h"
#include "comp1/plugin/PluginProcessor.h"

namespace gallery
{
std::unique_ptr<juce::AudioProcessor> make_comp1 (juce::File folder)
{
    return std::make_unique<comp1::PluginProcessor> (folder.getChildFile ("settings.xml"), folder.getChildFile ("Presets"));
}
} // namespace gallery
