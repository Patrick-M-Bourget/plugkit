#include "NativeEditors.h"
#include "gate1/plugin/PluginProcessor.h"

namespace gallery
{
namespace
{
void connectGate (juce::AudioProcessor& processor, GalleryProcessor& studies, StudyBindings& bindings)
{
    auto& gate = static_cast<gate1::PluginProcessor&> (processor);
    auto& state = gate.parameterState();
    // The ratio has an infinite endpoint. Both controls use the same linear
    // travel in 1 - 1 / ratio, so exchange normalized positions.
    auto& ratio = *state.getParameter ("gate_ratio");
    auto& strength = studies.parameter ("gate_strength");
    bindings.forwardGesture (strength, ratio);
    bindings.attachments.push_back (std::make_unique<juce::ParameterAttachment> (strength,
        [&bindings, &strength, &ratio] (float) {
            if (! bindings.updating) ratio.setValueNotifyingHost (strength.getValue());
        }));
    bindings.refresh = [&bindings, &ratio, &strength] {
        const juce::ScopedValueSetter<bool> guard (bindings.updating, true);
        if (! juce::approximatelyEqual (strength.getValue(), ratio.getValue()))
            strength.setValueNotifyingHost (ratio.getValue());
    };
}
} // namespace

extern const Product product_gate1 {
    "gate1",
    [] (const juce::File& folder) -> Processor {
        return std::make_unique<gate1::PluginProcessor> (folder.getChildFile ("settings.xml"), folder.getChildFile ("Presets"));
    },
    productSession<gate1::PluginProcessor>,
    [] (juce::AudioProcessor& processor) -> Momentary {
        auto& gate = static_cast<gate1::PluginProcessor&> (processor);
        return { [&gate] { return gate.keyListen(); }, [&gate] (bool on) { gate.setKeyListen (on); } };
    },
    connectGate
};
} // namespace gallery
