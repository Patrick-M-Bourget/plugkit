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

    // Use the same grab order as CompFollowAttachment. Capturing the played
    // curve before a manual edit and the drag itself form a single Undo step.
    const auto dial = [&] (const char* id, const char* target, bool macro) {
        auto& parameter = *state.getParameter (target);
        bindings.forwardGesture (studies.parameter (id), parameter, [&comp, &history, macro] (bool starting) {
            if (starting)
            {
                history.beginTransaction();
                if (macro) comp.followComp();
                else comp.stopFollowingComp();
            }
            else history.endTransaction();
        });
        watch (id, [&parameter] (float value) { parameter.setValueNotifyingHost (parameter.convertTo0to1 (value)); });
    };
    dial ("comp", "comp", true);
    dial ("comp_threshold", "threshold", false);
    dial ("ratio", "ratio", false);
    watch ("comp_follow", [&comp] (float on) {
        if (on > 0.5f) comp.followComp();
        else comp.stopFollowingComp();
    });
    watch ("comp_style", [&comp] (float index) { comp.chooseStyle (static_cast<comp1::Style> (juce::roundToInt (index))); });

    // Quick sources are Gallery starting points. Apply them through the
    // product's style and manual controls while keeping the current threshold.
    watch ("comp_source", [&comp, &history, &state] (float index) {
        const auto& profile = preview::Compressor::profiles.at (static_cast<size_t> (juce::roundToInt (index)));
        const auto value = [&state] (const char* id, float v) {
            auto* p = state.getParameter (id);
            return plugkit::ui::NewValue { p, p->convertTo0to1 (v) };
        };
        const auto threshold = static_cast<float> (comp.playedCurve().thresholdDb);
        history.beginTransaction();
        comp.chooseStyle (static_cast<comp1::Style> (profile.style));
        comp.stopFollowingComp();
        history.setAsOneEdit ({
            value ("threshold", threshold), value ("ratio", profile.ratio), value ("knee", profile.knee),
            value ("attack", profile.attack), value ("release", profile.release), value ("hold", 0), value ("range", 60),
            value ("gate", profile.style == 4 ? 1 : 0), value ("gate_threshold", -40),
            value ("detection_high_pass_on", 1), value ("detection_high_pass_frequency", profile.highPass),
            value ("detection_low_pass_on", 1), value ("detection_low_pass_frequency", 14000),
            value ("detection_band_on", 1), value ("detection_band_frequency", profile.bell),
            value ("detection_band_gain", profile.boost), value ("detection_band_q", 1.2f)
        });
        history.endTransaction();
    });

    // A preset, undo or edit in the live editor can change all five values.
    // Read them together without feeding a style change back to the product.
    bindings.refresh = [&bindings, &comp, &state, &studies] {
        const juce::ScopedValueSetter<bool> guard (bindings.updating, true);
        const auto show = [&studies] (const char* id, double value) {
            auto& p = studies.parameter (id);
            const auto next = p.convertTo0to1 (static_cast<float> (value));
            if (! juce::approximatelyEqual (p.getValue(), next)) p.setValueNotifyingHost (next);
        };
        const auto read = [&state] (const char* id) { return state.getRawParameterValue (id)->load(); };
        const bool follow = read ("comp_follow") > 0.5f;
        show ("comp_style", read ("style"));
        show ("comp_follow", follow ? 1 : 0);
        show ("comp", read ("comp"));
        show ("comp_threshold", comp.playedCurve().thresholdDb);
        show ("ratio", follow ? comp.followedRatio() : read ("ratio"));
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
