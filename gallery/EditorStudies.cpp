#include "EditorStudies.h"
#if defined (PLUGKIT_GALLERY_EDITORS)
#include "NativeEditors.h"
#endif

#include "plugkit/ui/DelayControls.h"
#include "plugkit/ui/DetectorActions.h"
#include "plugkit/ui/GateControls.h"
#include "plugkit/ui/MeterLabel.h"
#include "plugkit/ui/OutputMeter.h"
#include "plugkit/ui/PluginFooter.h"
#include "plugkit/ui/WetGateBinding.h"

#include <cmath>

namespace gallery::catalogue
{
// A linked exercise shares the live editor's undo boundaries and has no second
// preset library, bypass or output tray. Standalone examples still own a session.
plugkit::ui::EditHistory& studyEdits (PageContext& page, Specimen& s)
{
#if defined (PLUGKIT_GALLERY_EDITORS)
    if (auto* live = page.liveStudies)
        return live->factory.session (*live->instance.processor).editHistory();
#endif
    return s.make<plugkit::ui::EditHistory> (page.processor);
}

StudyFrame& studyFrame (PageContext& page, Specimen& s, const juce::String& name)
{
    auto config = preview::Editor::commonConfig (page.processor);
    config.productName = "PlugKit Gallery " + name;
    if (name == "delay1" || name == "reverb1")
    {
        // Neither plugin restores frozen audio when a preset or session loads.
        config.migrate = [migrate = config.migrate, id = name == "delay1" ? "delay_freeze" : "reverb_freeze"] (juce::ValueTree& state) {
            migrate (state);
            auto freeze = state.getChildWithProperty ("id", id);
            if (freeze.isValid()) freeze.setProperty ("value", 0, nullptr);
        };
    }
    config.window = { { t::layout::editorLargeWidth, t::layout::editorLargeHeight }, { 960, 600 }, { 2560, 1600 } };
    if (name == "gate1")
        config.window.defaultSize = { plugkit::ui::gate::windowWidth, plugkit::ui::gate::windowHeight };
    static constexpr char shortTail[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="decay" value="0.7"/><PARAM id="reverb_sync" value="0"/><PARAM id="pre_delay_ms" value="12"/></plugkit_gallery>)";
    static constexpr char longTail[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="decay" value="5.2"/><PARAM id="reverb_sync" value="0"/><PARAM id="pre_delay_ms" value="95"/></plugkit_gallery>)";
    static constexpr char slap[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="delay_sync" value="1"/><PARAM id="echo_note" value="6"/><PARAM id="feedback" value="15"/></plugkit_gallery>)";
    static constexpr char repeats[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="delay_sync" value="1"/><PARAM id="echo_note" value="10"/><PARAM id="feedback" value="76"/></plugkit_gallery>)";
    static constexpr char gentle[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="gain_scale" value="50"/></plugkit_gallery>)";
    static constexpr char strong[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="gain_scale" value="150"/></plugkit_gallery>)";
    static constexpr char tight[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="threshold" value="-26"/><PARAM id="range" value="48"/></plugkit_gallery>)";
    static constexpr char soft[] = R"(<plugkit_gallery version="1" partial="1"><PARAM id="threshold" value="-44"/><PARAM id="range" value="14"/></plugkit_gallery>)";
    if (name == "reverb1")
        config.factoryPresets = { { "Short room", shortTail, sizeof (shortTail) - 1 }, { "Long tail", longTail, sizeof (longTail) - 1 } };
    else if (name == "delay1")
        config.factoryPresets = { { "Slap", slap, sizeof (slap) - 1 }, { "Repeats", repeats, sizeof (repeats) - 1 } };
    else if (name == "eq1")
        config.factoryPresets = { { "Subtle", gentle, sizeof (gentle) - 1 }, { "Strong", strong, sizeof (strong) - 1 } };
    else
        config.factoryPresets = { { "Tight", tight, sizeof (tight) - 1 }, { "Soft", soft, sizeof (soft) - 1 } };
    return s.make<StudyFrame> (page.processor, std::move (config), name);
}

StudyFrame& mountStudy (PageContext& page, Specimen& s, const juce::String& name, preview::StereoOutput* levels)
{
    using namespace plugkit::ui;
    auto& frame = studyFrame (page, s, name);
    auto& p = page.processor;
    OutputPopover::Options outputOptions;
    auto config = PluginFooter::Config::standardOutput (p.parameterState(), "bypass", outputOptions,
                                                       [levels] { return levels ? levels->autoGainDb() : 0.0; });
    auto& footer = s.make<PluginFooter> (p, p.parameterState(), frame.session, std::move (config));
    auto choice = [&] (const char* id, const char* label, const char* help, staple::ChoiceChip::Config options = {}) -> FooterSelector& {
        auto& item = s.make<FooterSelector> (p.parameter (id), frame.session.editHistory(), label, options);
        staple::setHelp (item, help, label);
        footer.addLeft (item);
        return item;
    };
    const auto keyConfig = [&page] {
        if (auto* editor = dynamic_cast<juce::AudioProcessorEditor*> (page.liveEditor))
            return FooterSelector::sidechainKey (*editor->getAudioProcessor());
        return WetGateBinding::keyConfig();
    };
    if (name == "gate1")
    {
        choice ("gate_key", "Key", "Trigger from this track or a simulated external sidechain.", keyConfig());
        auto& history = frame.session.editHistory();
        auto& mode = s.make<FooterSelector> (p.parameter ("gate_mode"), history, "Mode");
        auto& ahead = s.make<gate::Lookahead> (p.parameter ("gate_ahead_on"), p.parameter ("gate_ahead"));
        gate::mountSettings (footer, ahead, mode);
    }
    if (name == "delay1" || name == "reverb1")
    {
        auto& key = choice (name == "delay1" ? "delay_key" : "reverb_key", "Key", "Choose the key for Duck and Gate.", keyConfig());
        WetGateBinding::helpKey (key.chip(), WetGateBinding::KeyFeed::simulated);
    }
    if (name == "delay1")
    {
        auto& history = frame.session.editHistory();
        auto& change = s.make<FooterSelector> (p.parameter ("delay_change"), history, "Time Change", delay::timeChangeLabels());
        auto& stereo = s.make<FooterSelector> (p.parameter ("delay_mode"), history, "Mode");
        auto& start = s.make<FooterSelector> (p.parameter ("delay_start"), history, "Start");
        delay::mountRouting (footer, change, stereo, start);
        s.make<juce::ParameterAttachment> (p.parameter ("delay_mode"), [&stereo, &start] (float mode) {
            delay::showStartSide (stereo, start, juce::roundToInt (mode) == 2);
        }).sendInitialUpdate();
    }
    frame.editor.mount (s.stage(), footer);
    s.place (frame, s.stageBounds());
    return frame;
}

void fitStudy (Specimen& s, StudyFrame& frame, int width, int height)
{
    frame.editor.study.setSize (width, height);
    frame.editor.resized();
    const auto size = frame.session.windowFor (plugkit::ui::Session::View::full).defaultSize;
    s.onFit = [&s, &frame, size] (int available) { s.fitWindow (available, frame.editor, frame, size.x, size.y); };
}

// Keep the controls at their original logical coordinates when the Gallery narrows.
void fitLinkedStudy (Specimen& s, int width, int height)
{
    auto& body = s.make<Painted> ([] (juce::Graphics& g, juce::Rectangle<int>) { g.fillAll (colour::bg0); });
    body.setInterceptsMouseClicks (false, true);
    const auto controls = s.stage().getChildren();
    for (auto* child : controls) body.addChildComponent (child);
    s.fitControls (body, width, [height] { return height; });
}

void studyMeter (Specimen& s, int width, int bottom, preview::StereoOutput& levels, juce::RangedAudioParameter& listen)
{
    auto& label = s.make<plugkit::ui::MeterLabel> ("Out");
    auto& meter = s.make<plugkit::ui::OutputMeter> (levels);
    s.place (label, {});
    s.place (meter, {});
    label.place (meter, { width - t::layout::meterWidth, 0, t::layout::meterWidth, bottom });
    s.make<juce::ParameterAttachment> (listen, [&label, &meter] (float active) {
        label.setKeyListen (meter, active > 0.5f);
    }).sendInitialUpdate();
}

void followKeyAvailability (PageContext& page, Specimen& s, staple::IconButton& button,
                            const char* source, juce::RangedAudioParameter& listen)
{
    auto& key = page.parameter (source);
    auto& bypass = page.parameter ("bypass");
    auto refresh = [&p = page.processor, &button, &key, &bypass, &listen] (float) {
        const bool missing = key.getValue() > 0.5f && p.send() == GalleryProcessor::Send::disconnected;
        if (! plugkit::ui::detector::updateAuditionAvailability (button, bypass.getValue() > 0.5f, missing)
            && listen.getValue() > 0.5f)
            listen.setValueNotifyingHost (0);
    };
    s.make<juce::ParameterAttachment> (key, refresh);
    s.make<juce::ParameterAttachment> (bypass, refresh);
    s.make<juce::ParameterAttachment> (page.processor.sidechain, refresh).sendInitialUpdate();
}
} // namespace gallery::catalogue
