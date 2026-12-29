#include "NativeEditors.h"
#include "CompressorPreview.h"
#include "comp1/plugin/PluginProcessor.h"
#include "comp1/plugin/PluginEditor.h"
#include "comp1/plugin/LearnAction.h"
#include "comp1/plugin/MainPanel.h"

namespace gallery
{
juce::Component& liveCompPanel (juce::Component& editor, Specimen& study)
{
    auto& native = dynamic_cast<comp1::PluginEditor&> (editor);
    auto& processor = static_cast<comp1::PluginProcessor&> (*native.getAudioProcessor());
    auto& panel = study.make<comp1::MainPanel> (processor, native.levelHistory());
    panel.setSize (panel.idealWidth(), panel.idealHeight());
    return panel;
}

namespace
{
void connectCompressor (juce::AudioProcessor& processor, GalleryProcessor& studies, StudyBindings& bindings)
{
    auto& comp = static_cast<comp1::PluginProcessor&> (processor);
    auto& state = comp.parameterState();
    auto& history = comp.session().editHistory();
    const auto watch = [&] (const char* id, auto change) {
        bindings.attachments.push_back (std::make_unique<juce::ParameterAttachment> (studies.parameter (id),
            [&bindings, change] (float value) { if (! bindings.updating) change (value); }));
    };

    // Only the threshold has a live, adaptive value distinct from host automation.
    auto& parameter = *state.getParameter ("threshold");
    bindings.forwardGesture (studies.parameter ("comp_threshold"), parameter, [&comp, &history] (bool starting) {
        if (starting)
        {
            history.beginTransaction();
            if (comp.autoThresholdOn()) comp.setAutoThreshold (false);
        }
        else history.endTransaction();
    });
    watch ("comp_threshold", [&parameter] (float value) { parameter.setValueNotifyingHost (parameter.convertTo0to1 (value)); });
    bindings.refresh = [&bindings, &comp, &studies] {
        const juce::ScopedValueSetter<bool> guard (bindings.updating, true);
        auto& p = studies.parameter ("comp_threshold");
        const auto next = p.convertTo0to1 (static_cast<float> (comp.effectiveThresholdDb()));
        if (! juce::approximatelyEqual (p.getValue(), next)) p.setValueNotifyingHost (next);
    };
}
} // namespace

extern const Product product_comp1 {
    "comp1",
    [] (const juce::File& folder) -> Processor {
        return std::make_unique<comp1::PluginProcessor> (folder.getChildFile ("settings.xml"), folder.getChildFile ("Presets"));
    },
    productSession<comp1::PluginProcessor>,
    [] (juce::AudioProcessor&) { return Momentary {}; },
    connectCompressor
};
} // namespace gallery
