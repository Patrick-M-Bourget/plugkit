#include "NativeEditors.h"
#include "gate1/plugin/PluginProcessor.h"

namespace gallery
{
namespace
{
// The product stores relative trims. The inset and the individual controls
// in the Gallery use milliseconds. Let the processor handle Source changes,
// including the new default trims, key filters, ratio and hysteresis.
void connectGate (juce::AudioProcessor& processor, GalleryProcessor& studies, StudyBindings& bindings)
{
    auto& gate = static_cast<gate1::PluginProcessor&> (processor);
    auto& state = gate.parameterState();
    const auto watch = [&] (const char* id, auto change) {
        bindings.attachments.push_back (std::make_unique<juce::ParameterAttachment> (studies.parameter (id),
            [&bindings, change] (float value) { if (! bindings.updating) change (value); }));
    };
    watch ("gate_source", [&gate] (float index) { gate.chooseSource (static_cast<gate1::Source> (juce::roundToInt (index))); });

    // The ratio has an infinite endpoint. Both controls use the same linear
    // travel in 1 - 1 / ratio, so exchange normalized positions.
    auto& ratio = *state.getParameter ("gate_ratio");
    auto& strength = studies.parameter ("gate_strength");
    bindings.forwardGesture (strength, ratio);
    watch ("gate_strength", [&ratio, &strength] (float) { ratio.setValueNotifyingHost (strength.getValue()); });
    const auto bindTime = [&] (const char* id, const char* trimId, auto field) {
        auto& trim = *state.getParameter (trimId);
        bindings.forwardGesture (studies.parameter (id), trim);
        watch (id, [&gate, &trim, field] (float ms) {
            const auto value = gate1::trimFor (field (gate.heldUntrimmedTiming()), ms);
            trim.setValueNotifyingHost (trim.convertTo0to1 (static_cast<float> (value)));
        });
    };
    bindTime ("attack", "gate_attack_trim", [] (auto times) { return times.attackMs; });
    bindTime ("hold", "gate_hold_trim", [] (auto times) { return times.holdMs; });
    bindTime ("release", "gate_release_trim", [] (auto times) { return times.releaseMs; });

    // Read the applied times together after all the Source or preset writes.
    // A rounded millisecond value must never feed back into a native trim.
    bindings.refresh = [&bindings, &gate, &studies, &state, &ratio, &strength] {
        const juce::ScopedValueSetter<bool> guard (bindings.updating, true);
        const auto move = [] (auto& target, float position) {
            if (! juce::approximatelyEqual (target.getValue(), position)) target.setValueNotifyingHost (position);
        };
        move (studies.parameter ("gate_source"), state.getParameter ("gate_source")->getValue());
        move (strength, ratio.getValue());
        const auto times = gate.heldSettings();
        const auto display = [&] (const char* id, double ms) {
            auto& time = studies.parameter (id);
            move (time, time.convertTo0to1 (static_cast<float> (ms)));
        };
        display ("attack", times.attackMs);
        display ("hold", times.holdMs);
        display ("release", times.releaseMs);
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
