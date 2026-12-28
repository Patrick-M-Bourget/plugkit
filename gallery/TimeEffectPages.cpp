#include "EditorStudies.h"

#include "DelayPreview.h"
#include "ReverbPreview.h"
#include "plugkit/ui/DelayControls.h"
#include "plugkit/ui/DecayResponse.h"
#include "plugkit/ui/DetectorActions.h"
#include "plugkit/ui/FieldFloor.h"
#include "plugkit/ui/LoopFilterResponse.h"
#include "plugkit/ui/ReverbControls.h"
#include "plugkit/ui/ReverbVisualizer.h"
#include "plugkit/ui/TimeEffectActions.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/WetGateBinding.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/CompactRow.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"
#include "plugkit/ui/staple/controls/Popover.h"
#include "plugkit/ui/staple/controls/SectionTab.h"
#include "plugkit/ui/staple/controls/SegmentedSwitch.h"
#include "plugkit/ui/staple/controls/Wheel.h"

#include <cmath>

namespace gallery::catalogue
{
// A 120 BPM offbeat key, independent of both the input and the effect tail.
double sidechainLevel (int tick)
{
    return std::max (-90.0, -5.0 - ((tick + 8) % 15) * 8.0);
}

std::pair<staple::SlideOutPanel&, staple::ParameterRing&> delayDials (PageContext& page, Specimen& s, int width, int height,
                                   staple::IconButton& tap, staple::IconButton& sync,
                                   plugkit::ui::DelayVisualizer& view, preview::StereoOutput& levels)
{
    using Icon = staple::Icon;
    auto reading = [] (juce::String id) -> staple::LabelledKnob::Reading {
        namespace text = plugkit::ui::valueText;
        if (id == "delay_feel") return [] (double value) { return text::signedTime (value); };
        if (id == "delay_pitch") return [] (double value) { return text::semitones (juce::roundToInt (value)); };
        if (id == "delay_drive")
            return [] (double db) { return juce::String (db, 1) + " dB"; };
        if (id == "delay_tone")
            return [] (double hz) { return hz >= 20000 ? juce::String ("Off") : text::frequency (hz); };
        if (id == "lowcut")
            return [] (double hz) { return hz <= 20 ? juce::String ("Off") : text::frequency (hz); };
        if (id == "delay_spread")
            return [] (double ms) { return text::time (ms); };
        return [] (double value) { return text::percent (value); };
    };
    using Ring = staple::ParameterRing;
    namespace controls = plugkit::ui::delay;
    auto& strip = s.make<staple::ControlStrip>();
    auto& time = s.make<staple::Wheel> (page.parameter ("echo_ms"), "Time", refined::wheelCompact);
    controls::configureWheel (time, page.parameter ("feedback"), page.parameter ("delay_style"), tap, sync);
    auto& channels = s.make<staple::SegmentedSwitch> (page.parameter ("delay_channel"));
    channels.setRefined (true);
    staple::setHelp (channels, "Choose the side that Time adjusts in Dual mode.", "Time Channel");
    auto outer = [&] (auto& control, const char* id, const char* help, Ring::Fill fill = Ring::Fill::fromStart) -> Ring& {
        auto& ring = s.make<Ring> (control.knob(), page.parameter (id), fill);
        ring.setStyle (Ring::Style::hairline);
        ring.spokenValue = reading (id);
        staple::setHelp (ring, help, page.parameter (id).getName (64));
        return ring;
    };
    auto& spread = outer (time, "delay_spread", "Offset the left and right echoes in Single mode.");
    auto& cross = outer (time, "delay_cross", "Set how much of each repeat crosses to the other side in Ping-pong mode.");
    std::array<staple::LabelledKnob*, 6> effects {};
    auto dial = [&] (int index, const char* id, const char* label, Icon icon) -> staple::LabelledKnob& {
        auto& knob = s.make<staple::LabelledKnob> (page.parameter (id), label, index == 2 || index == 3 ? refined::medium : refined::small, reading (id));
        knob.setLook (staple::Knob::Look::refined, icon);
        effects[static_cast<size_t> (index)] = &knob;
        return knob;
    };
    auto& feel = dial (2, "delay_feel", "Feel", Icon::lookahead);
    feel.knob().setBipolar (true);
    feel.setHint ("Push echoes earlier or later.");
    auto& tone = dial (3, "delay_tone", "Tone", Icon::tone);
    tone.setHint ("Darken each repeat with Tone. Turn the outer ring to remove bass.");
    auto& low = outer (tone, "lowcut", "Remove bass from each repeat. Turn fully left for Off.", Ring::Fill::band);
    low.setBandScale ({ 20.0, 20000.0,
                        [] (double a, double b, double x) { return a * std::pow (b / a, x); },
                        [] (double a, double b, double x) { return std::log (x / a) / std::log (b / a); } });
    auto& pitch = dial (0, "delay_pitch", "Pitch", Icon::shimmer);
    pitch.setHint ("Shift repeats in semitones.");
    pitch.knob().setBipolar (true);
    pitch.knob().setNumericFace ([&pitch] (double) { return pitch.valueText(); });
    dial (1, "delay_diffuse", "Diffuse", Icon::shimmer).setHint ("Smear the repeats into a wash.");
    auto& drive = dial (4, "delay_drive", "Drive", Icon::clip);
    auto& wow = outer (drive, "delay_wow", "Add tape wobble.");
    controls::configureDrive (drive, wow);
    auto& stereo = dial (5, "width", plugkit::ui::WetGateBinding::widthCaption, Icon::width);
    auto& duck = outer (stereo, "delay_duck", "Lower the echoes as the key plays.");
    plugkit::ui::WetGateBinding::configureWidth (stereo, duck);
    s.place (strip, {});
    s.place (time, {});
    for (auto* k : effects) s.place (*k, {});
    s.place (low, {});
    s.place (wow, {});
    s.place (duck, {});
    s.place (channels, {});
    auto& panel = s.make<staple::SlideOutPanel> (-60, 0, "Gate Release", "RELEASE", "", "");
    s.stage().addChildComponent (panel);
    auto& tab = s.make<staple::SectionTab> ("Gate");
    tab.isOn = [&p = page.processor] { return p.parameter ("gate_on").getValue() > 0.5f; };
    s.make<juce::ParameterAttachment> (page.parameter ("gate_on"), [&tab] (float) { tab.repaint(); });
    plugkit::ui::WetGateBinding::attachTab (tab, panel, view);
    s.place (tab, {});
    const auto pitchSwitch = [&] (const char* id, Icon icon, const char* hint) -> staple::IconButton& {
        const auto title = page.parameter (id).getName (64);
        auto& button = s.make<staple::IconButton> (title, icon);
        button.setTitle (title);
        button.setIconSize (14);
        button.setLitColour (colour::curveMain);
        button.setClickingTogglesState (true);
        staple::setHelp (button, hint, title);
        s.make<juce::ButtonParameterAttachment> (page.parameter (id), button);
        s.place (button, {});
        return button;
    };
    auto& mirror = pitchSwitch ("delay_mirror", Icon::mirror, "Shift the right echo in the opposite direction.");
    auto& loop = pitchSwitch ("delay_loop", Icon::restart, "Apply pitch again on every pass through the loop.");
    auto timeHint = [&p = page.processor, &time, read = page.processor.delayBindings().read] (float) {
        const auto settings = read();
        const int mode = staple::choiceOf (p.parameter ("delay_mode"));
        const bool right = mode == 1 && staple::choiceOf (p.parameter ("delay_channel")) == 1;
        const auto note = right ? settings.noteRight : settings.noteLeft;
        constexpr double limit = 8.0;
        const double seconds = settings.sync ? plugkit::noteSeconds (note, settings.tempo) : 0.0;
        plugkit::ui::timeEffect::showTimeHelp (time.knob(), controls::timeHint (mode == 1, right, mode == 2), seconds > limit, limit, seconds);
    };
    for (auto id : { "delay_tempo", "echo_note", "echo_right" })
        s.make<juce::ParameterAttachment> (page.parameter (id), timeHint);
    // Time Channel belongs to the editor, outside the host parameter list.
    // Mirror a user's choice through the opposite switch's existing action.
    // Calling the action directly avoids generating a second button event.
    if (page.liveEditor)
    {
        using Switch = staple::SegmentedSwitch;
        struct ChannelLink final : juce::Button::Listener
        {
            ChannelLink (Switch& editor, Switch& study) : switches { &editor, &study }
            {
                for (auto& source : switches)
                    for (int i : { 0, 1 }) source->segment (i).addListener (this);
                if (editor.chosen() != study.chosen()) study.segment (editor.chosen()).onClick();
            }
            ~ChannelLink() override
            {
                for (auto& source : switches)
                    if (source) for (int i : { 0, 1 }) source->segment (i).removeListener (this);
            }
            void buttonClicked (juce::Button* button) override
            {
                for (int from : { 0, 1 })
                    if (auto* target = switches[1 - from].getComponent();
                        target && button->getParentComponent() == switches[from].getComponent())
                        target->segment (button == &switches[from]->segment (1) ? 1 : 0).onClick();
            }
            juce::Component::SafePointer<Switch> switches[2];
        };
        auto* source = descendant<Switch> (*page.liveEditor, "Time Channel");
        jassert (source);
        if (source) s.make<ChannelLink> (*source, channels);
    }
    auto update = [&p = page.processor, &time, &spread, &cross, &channels, &view, timeHint] (float) {
        const bool synced = p.parameter ("delay_sync").getValue() > 0.5f;
        const int mode = staple::choiceOf (p.parameter ("delay_mode"));
        const bool right = mode == 1 && staple::choiceOf (p.parameter ("delay_channel")) == 1;
        const auto* id = right ? (synced ? "echo_right" : "echo_right_ms") : (synced ? "echo_note" : "echo_ms");
        auto& param = p.parameter (id);
        controls::attachTime (time, param, synced);
        timeHint (0);
        view.setTimeChannel (right ? 1 : 0);
        channels.setVisible (mode == 1);
        controls::selectRing (time, spread, cross, mode == 0, mode == 2);
    };
    for (auto id : { "delay_sync", "delay_mode", "delay_channel" })
        s.make<juce::ParameterAttachment> (page.parameter (id), update);
    update (0);
    view.setBounds (controls::layOut ({ 0, 0, width, height }, strip, time, effects, low, wow, duck, channels, mirror, loop, tab));
    view.setCoveredBottom (staple::ControlStrip::coveredDisplay (refined::wheelCompact));
    studyMeter (s, width, strip.getY(), levels, page.processor.wetListen);
    if (page.state == State::hover) s.setOnShown ([&tab] { tab.setOpen (true); });
    return { panel, duck };
}

staple::IconButton& freezeButton (PageContext& page, Specimen& s, const char* id, juce::Rectangle<int> bounds, const char* help)
{
    auto& button = s.make<staple::IconButton> ("Freeze", staple::Icon::freeze);
    auto& state = page.parameter (id);
    plugkit::ui::timeEffect::bindFreeze (button, help, state.getValue() > 0.5f, [&p = page.processor, id] (bool on) {
        p.set (id, on ? 1 : 0);
    });
    s.make<juce::ParameterAttachment> (state, [&button] (float on) { plugkit::ui::timeEffect::showFreeze (button, on > 0.5f); });
    s.place (button, bounds);
    return button;
}

void keyListenButton (PageContext& page, Specimen& s, plugkit::ui::TimeEffectView& view, const char* source)
{
    auto& button = s.make<staple::IconButton> ("Key Listen", staple::Icon::headphones);
    auto& listen = page.processor.wetListen;
    plugkit::ui::timeEffect::bindKeyListen (button, [&listen] (bool held) { listen = held; });
    s.make<juce::ParameterAttachment> (listen, [&button] (float held) {
        plugkit::ui::detector::showAudition (button, held > 0.5f);
    }).sendInitialUpdate();
    followKeyAvailability (page, s, button, source, listen);
    s.place (button, view.keyListenTarget());
}

plugkit::ui::WetGateBinding& bindWetGate (PageContext& page, Specimen& s, staple::SlideOutPanel& card,
                                        staple::IconButton& power, plugkit::ui::EditHistory& edits, const juce::String& prefix)
{
    using namespace plugkit::ui;
    auto& p = page.processor;
    const bool delay = prefix == "delay_";
    WetGateBinding::Parameters params { p.parameter (delay ? "gate_on" : "reverb_gate"),
                                       p.parameter (delay ? "delay_gate_threshold" : "reverb_threshold"),
                                       p.parameter (prefix + "release"), p.parameter (prefix + "gate_auto"),
                                       p.parameter (prefix + "hold"), p.parameter (prefix + "hold_note"),
                                       p.parameter (prefix + "hold_sync") };
    return s.make<WetGateBinding> (card, power, params, edits);
}

// Each live session retains its own simulated playhead. This never edits a plugin parameter.
plugkit::ui::FooterReadout& hostTempo (PageContext& page, Specimen& s, juce::Component& view, juce::Rectangle<int> freeze)
{
    using namespace plugkit::ui;
    auto& tempo = s.make<FooterReadout> ("Tempo", "BPM", "");
    tempo.makeDraggable ("Tempo", "Drag to change the simulated host tempo. Double-click for 120 BPM.");
    s.make<Attachment> (page.parameter ("delay_tempo"), tempo.setting());
    tempo.setting().onValueChange = [&tempo] { tempo.setButtonText (juce::String (juce::roundToInt (tempo.setting().getValue())) + " BPM"); };
    tempo.setting().onValueChange();
    s.place (tempo, { view.getRight() - TimeEffectView::cornerRight - 82, freeze.getY(), 82, freeze.getHeight() });
    return tempo;
}

void delayPage (PageContext& page)
{
    {
        using namespace plugkit::ui;
        constexpr int width = 1000, height = 510;
        auto& s = page.add ("delay1   /   Visualizer study", "ui/plugkit/ui/DelayVisualizer.h + DelayControls.h",
                            page.hasLiveEditor ? "In Dual, select Left or Right to edit that side with Time or the first echo. Drag BPM to simulate host tempo. Frequency shows four filter passes. Echoes are generated."
                            : "Try the Style dots on Time without changing Low Cut or Tone. Drag the first echo for time and the tail for feedback. In Frequency, lower Tone and drag it vertically for Resonance. Time Change and Ping-Pong Start are in the footer.", shellWidth (width), shellHeight (height));
        page.processor.set ("feedback", 72);
        page.processor.set ("lowcut", 20);
        page.processor.set ("delay_tone", 20000);
        auto& view = s.make<DelayVisualizer> (page.processor.delayBindings());
        s.place (view, { 0, 0, width - t::layout::meterWidth - t::layout::gap, 368 });
        auto& audio = s.make<preview::DelayOutput> (page.processor);
        using Icon = staple::Icon;
        const auto freeze = view.freezeTarget();
        view.setFrozenCaption ("FROZEN");
        freezeButton (page, s, "delay_freeze", freeze, "Holds the echoes playing now.");
        keyListenButton (page, s, view, "delay_key");
        auto& taps = s.make<staple::IconButton> ("Taps", Icon::predelay);
        plugkit::ui::delay::configureTaps (taps);
        s.make<juce::ButtonParameterAttachment> (page.parameter ("delay_taps"), taps);
        s.place (taps, view.tapsTarget());
        // The BPM readout stands in for the host. Tap and Sync belong to Time.
        auto& sync = s.make<staple::IconButton> ("Sync", Icon::note);
        s.make<std::unique_ptr<juce::ButtonParameterAttachment>> (timeEffect::bindSync (sync, page.parameter ("delay_sync"), timeEffect::Target::delay));
        auto& tempo = hostTempo (page, s, view, freeze);
        auto& tap = s.make<staple::IconButton> ("Tap", Icon::tap);
        for (auto* id : { "delay_sync", "delay_hold_sync", "gate_on" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&tempo, &p = page.processor] (float) {
                tempo.setEnabled (p.parameter ("delay_sync").getValue() > 0.5f ||
                                  (p.parameter ("gate_on").getValue() > 0.5f && p.parameter ("delay_hold_sync").getValue() > 0.5f));
            }).sendInitialUpdate();
        for (auto id : { "delay_mode", "delay_style", "delay_sync", "delay_freeze", "delay_taps", "gate_on", "delay_gate_threshold", "delay_gate_auto", "delay_duck",
                         "delay_start", "delay_cross", "delay_spread", "delay_wow", "delay_feel", "delay_resonance", "lowcut", "delay_tone", "delay_tempo", "echo_note", "echo_right", "echo_ms", "echo_right_ms" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&view] (float) { view.refresh(); });
        struct History final : juce::Timer
        {
            History (DelayVisualizer& target, GalleryProcessor& processor, preview::DelayOutput& out)
                : output (out), p (processor), view (target), bindings (processor.delayBindings()), bypass (*processor.parameterState().getRawParameterValue ("bypass"))
            {
                for (int i = 0; i < 120; ++i) timerCallback();
                startTimerHz (preview::DelayPreview::rate);
            }
            ~History() override { stopTimer(); }
            void timerCallback() override
            {
                const double input = std::max (-85.0, -4.0 - (step % 15) * 5.5 - (step % 60) / 15 * 6);
                const bool off = bypass.load() > 0.5f;
                auto read = [this] (const char* id) {
                    auto& param = p.parameter (id);
                    return param.convertFrom0to1 (param.getValue());
                };
                signal.change = juce::roundToInt (read ("delay_change"));
                signal.pitch = read ("delay_pitch");
                signal.inputGainDb = read ("input_gain");
                signal.inputPan = read ("input_pan") / 100.0;
                signal.mirror = read ("delay_mirror") > 0.5f;
                signal.inLoop = read ("delay_loop") > 0.5f;
                const auto key = read ("delay_key") > 0.5f ? std::optional<double> (p.send() == GalleryProcessor::Send::offbeat ? sidechainLevel (step) : -90.0) : std::nullopt;
                const auto levels = signal.advance (bindings, input, off, read ("delay_drive"),
                                                    read ("delay_diffuse") / 100.0, key);
                keyDb = levels.keyDb;
                view.update (levels, 1.0 / preview::DelayPreview::rate);
                output.render (signal, bindings, input, keyDb, read ("mix") / 100.0, read ("delay_release"), off);
                if (duckRing) duckRing->setLiveAmount (off ? 0.0 : output.ducker.lastGainReductionDb() / 24.0);
                step = (step + 1) % 120;
            }
            juce::Component::SafePointer<staple::ParameterRing> duckRing;
            preview::DelayOutput& output;
            GalleryProcessor& p;
            DelayVisualizer& view;
            DelayVisualizer::Bindings bindings;
            std::atomic<float>& bypass;
            preview::DelayPreview signal;
            double keyDb = -90;
            int step = 0;
        };
        auto& feed = s.make<History> (view, page.processor, audio);
        if (page.state == State::hover)
            view.setView (DelayVisualizer::View::field);
        s.setHoverTarget (view.timeControl());
        auto [panel, duck] = delayDials (page, s, width, height, tap, sync, view, audio.output);
        feed.duckRing = &duck;
        auto* frame = page.hasLiveEditor ? nullptr : &mountStudy (page, s, "delay1", &audio.output);
        auto& edits = frame ? frame->session.editHistory() : studyEdits (page, s);
        auto& power = s.make<staple::IconButton> ("Gate", Icon::power);
        bindWetGate (page, s, panel, power, edits, "delay_");
        panel.threshold().readLevel = [&feed] { return feed.keyDb; };
        if (frame) fitStudy (s, *frame, width, height);
        else fitLinkedStudy (s, width, height);
        tap.onClick = [&p = page.processor, &edits, counter = preview::DelayTapTempo {}] () mutable {
            counter.tap (juce::Time::getMillisecondCounterHiRes() / 1000.0, p.delayBindings(), edits,
                         p.parameter ("echo_right"), p.parameter ("echo_right_ms"));
        };
    }
    // The live Frequency graph already draws the four editable passes.
    if (! page.hasLiveEditor)
    {
        auto& s = page.add ("LoopFilterResponse", "ui/plugkit/ui/LoopFilterResponse.h  (a painter)",
                            "This isolated response plot shows four trips through the feedback filters. Drag Low Cut or Tone in Frequency to compare the passes here.",
                            460, 200);
        auto& response = s.keep (std::make_shared<plugkit::ui::LoopFilterResponse>());
        response.setResponse (page.processor.delayBindings().loopGain, 4);
        response.setSize (460, 200);
        auto& painted = s.make<Painted> ([&response, &s] (juce::Graphics& g, juce::Rectangle<int> area) {
            g.setGradientFill (juce::ColourGradient::vertical (staple::LookAndFeel::surface (s, colour::refinedFaceEdge), 0, colour::bg0, static_cast<float> (area.getHeight())));
            g.fillRoundedRectangle (area.toFloat(), t::size::r3);
            g.setColour (colour::line1);
            for (int x = 46; x < area.getWidth(); x += 46)
                g.drawVerticalLine (x, 6, static_cast<float> (area.getHeight() - 6));
            response.paint (g, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        for (auto id : { "lowcut", "delay_tone", "delay_resonance" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&painted] (float) { painted.repaint(); });
        s.place (painted, s.stageBounds());
        s.setFixed (true);
    }

}

// Repeat a short burst every three seconds, with a deterministic starting frame for captures.
class ReverbPreview final : private juce::Timer
{
public:
    ReverbPreview (plugkit::ui::ReverbVisualizer& v, GalleryProcessor& p, juce::Component& frequency,
                   plugkit::ui::eq::BandParameters& post, const std::shared_ptr<preview::ReverbAnalysis>& analysis)
        : field (p, analysis, &post), view (v), layers (frequency)
    {
        for (int i = 0; i < 12; ++i) timerCallback();
        startTimerHz (30);
    }
    ~ReverbPreview() override { stopTimer(); }
    juce::Component::SafePointer<staple::ParameterRing> duckRing;
    preview::ReverbField field;
    double keyDb = -90;
private:
    void timerCallback() override
    {
        layers.setVisible (view.view() == plugkit::ui::ReverbVisualizer::View::frequency);
        const auto signal = field.advance (sidechainLevel (tick));
        tick = (tick + 1) % 15;
        view.update (signal, 1.0 / 30);
        keyDb = signal.keyDb;
        if (duckRing) duckRing->setLiveAmount (field.duckReductionDb() / 24.0);
    }
    plugkit::ui::ReverbVisualizer& view;
    juce::Component& layers;
    int tick = 0;
};

plugkit::ui::eq::BandParameters& frequencyLayers (PageContext& page, Specimen& s, juce::Component& parent, int pickerX,
                                               const std::shared_ptr<preview::ReverbAnalysis>& analysis)
{
    using namespace plugkit::ui;
    struct Host final : eq::EqHost
    {
        Host (EditHistory& edits, std::shared_ptr<preview::ReverbAnalysis> source)
            : history (edits), audio (std::move (source)) {}
        EditHistory& editHistory() override { return history; }
        double sampleRate() const override { return preview::ReverbAnalysis::rate; }
        AnalyzerSettings analyzerSettings() const override { return {}; }
        int analysisCapacity() const override { return preview::ReverbAnalysis::frame; }
        int readAnalysis (eq::Tap tap, float* destination, int maxSamples) override
        {
            if (tap == eq::Tap::sidechain) return 0;
            const bool dry = tap == eq::Tap::preEq;
            auto& cursor = dry ? lastDry : lastWet;
            if (cursor == audio->sequence) return 0;
            cursor = audio->sequence;
            const auto& input = dry ? audio->input : audio->wet;
            const int count = std::min (maxSamples, analysisCapacity());
            std::copy_n (input.data(), count, destination);
            return count;
        }
        EditHistory& history;
        std::shared_ptr<preview::ReverbAnalysis> audio;
        uint64_t lastDry = 0, lastWet = 0;
    };

    staple::markOverlayLayer (parent);
    auto place = [&parent] (juce::Component& c, juce::Rectangle<int> bounds) {
        parent.addAndMakeVisible (c);
        c.setBounds (bounds);
    };
    auto& edits = studyEdits (page, s);
    auto& host = s.make<Host> (edits, analysis);
    auto& decayHost = s.make<Host> (edits, analysis);
    auto& state = page.processor.parameterState();
    auto& filters = s.make<eq::BandParameters> (state, 6, [] (int slot, const juce::String& field) -> juce::String {
        if (slot == 1 || slot == 6)
            return field == eq::field::frequency ? (slot == 1 ? "reverb_lowcut" : "reverb_tone") : "";
        return "band" + juce::String (slot) + "_" + field;
    });
    filters.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowCut, .frequency = 80, .q = 0.7071, .slope = 6 });
    filters.setFixed (6, { .inUse = true, .shape = plugkit::Shape::HighCut, .frequency = 7000, .q = 0.7071, .slope = 6 });
    auto& shelves = s.make<eq::BandParameters> (state, 2, [] (int slot, const juce::String& field) -> juce::String {
        if (field == eq::field::frequency)
            return slot == 1 ? "low_decay_hz" : "high_decay_hz";
        return field == eq::field::gain ? (slot == 1 ? "low_decay" : "high_decay") : "";
    });
    shelves.setFixed (1, { .inUse = true, .shape = plugkit::Shape::LowShelf, .frequency = 250, .q = 0.7071, .slope = 6 });
    shelves.setFixed (2, { .inUse = true, .shape = plugkit::Shape::HighShelf, .frequency = 4000, .q = 0.7071, .slope = 6 });
    filters.setFixedName (1, "Low Cut");
    filters.setFixedName (6, "Brightness");
    shelves.setFixedName (1, "Low Decay");
    shelves.setFixedName (2, "High Decay");
    const eq::BandParameters::GainMapping multiplier {
        [] (double times) { return 20.0 * std::log10 (std::max (times, 1.0e-6)); },
        [] (double db) { return std::pow (10.0, db / 20.0); },
        [&state] (double times) {
            const double seconds = state.getRawParameterValue ("decay")->load();
            return DecayResponse::shelfReadout (times, seconds >= 20.0 ? std::numeric_limits<double>::infinity() : seconds,
                                               state.getRawParameterValue ("reverb_freeze")->load() > 0.5f);
        }
    };
    auto& curve = s.make<DecayResponse>();
    for (int slot : { 1, 2 })
        shelves.setGainMapping (slot, multiplier);
    auto& post = s.make<eq::EqDisplay> (host, s.make<eq::BandEditing> (filters, host.history));
    auto& decay = s.make<eq::EqDisplay> (decayHost, s.make<eq::BandEditing> (shelves, edits));
    post.cardDuringDrag = decay.cardDuringDrag = true;
    const display::DisplayGeometry shape { .width = parent.getWidth(), .height = parent.getHeight() - 42, .rangeDb = host.displayRangeDb() };
    const int left = juce::roundToInt (shape.xOf (DecayResponse::lowestHz));
    curve.setSize (juce::roundToInt (shape.xOf (DecayResponse::highestHz)) - left, shape.height);
    for (auto* view : { &post, &decay })
    {
        place (*view, { 0, 42, shape.width, shape.height });
        view->paintUnder = [&curve, view, &post, left] (juce::Graphics& g, const auto&) {
            juce::Graphics::ScopedSaveState saved (g);
            g.setOrigin (left, 0);
            curve.paint (g, staple::LookAndFeel::accent (*view, colour::curveMain).withMultipliedAlpha (view == &post ? 0.45f : 1.0f));
        };
    }
    auto refresh = [&state, &curve, &post, &decay] {
        auto read = [&state] (const char* id) {
            auto& param = *state.getParameter (id);
            return param.convertFrom0to1 (param.getValue());
        };
        const auto seconds = read ("decay"), low = read ("low_decay");
        const auto high = preview::trebleDecay (read ("high_decay"), read ("reverb_tone"));
        const auto lf = read ("low_decay_hz"), hf = std::max (lf * 1.25f, read ("high_decay_hz"));
        const bool held = seconds >= 20 || read ("reverb_freeze") > 0;
        curve.setDecay ([=] (double hz) { return held ? 50.0 : DecayResponse::tankDecaySeconds (hz, seconds, low, high, lf, hf); });
        post.repaint();
        decay.repaint();
    };
    for (auto id : { "decay", "reverb_freeze", "reverb_tone", "low_decay", "high_decay", "low_decay_hz", "high_decay_hz" })
        s.make<juce::ParameterAttachment> (page.parameter (id), [refresh] (float) { refresh(); });
    refresh();
    auto& layer = page.parameter ("eq_layer");
    auto& picker = s.make<staple::SegmentedSwitch> (layer);
    picker.setNavigation (true);
    picker.setRefined (true);
    place (picker, { pickerX, 10, picker.idealWidth(), picker.height });
    s.make<juce::ParameterAttachment> (layer, [&post, &decay] (float index) {
        post.setVisible (index < 0.5f);
        decay.setVisible (index >= 0.5f);
    }).sendInitialUpdate();
    return filters;
}

staple::Wheel& decayWheel (PageContext& page, Specimen& s)
{
    auto& wheel = s.make<staple::Wheel> (page.parameter ("decay"), "Decay", refined::wheelCompact,
        [] (double v) { return plugkit::ui::valueText::decay (v, 20.0); }, "Turn fully clockwise for Infinite to keep adding sound. Freeze holds the tail and blocks new input.");
    wheel.setSatellite (page.parameter ("size"), "Size", percent, "Change the size of the space.");
    wheel.setStopDots (page.parameter ("reverb_space"), reverbSpaceNames(),
                       "Click a dot or use the arrow keys to choose a space. Drag between dots to blend. Other settings stay put.");
    wheel.setLook (staple::Knob::Look::refined);
    staple::useDecayEntry (wheel.knob());
    return wheel;
}

void reverbPage (PageContext& page)
{
    using namespace plugkit::ui;
    auto analysis = std::make_shared<preview::ReverbAnalysis>();
    using Knob = staple::LabelledKnob;
    using Icon = staple::Icon;
    {
        constexpr int width = 1000, height = 534;
        auto& s = page.add ("reverb1   /   Space study", "ReverbVisualizer + ControlStrip + Wheel",
                            page.hasLiveEditor ? "Linked controls with a simulated reverb tail. Drag BPM to change the host tempo. Move a node in Tail, Room or Field, then compare the live editor above."
                            : "Hover over Tail, Room or Field for names. Drag a node to see its value and direction. Tone pairs Brightness with Low Cut. Turn the Width ring for Duck. Hold the headphones to see the simulated key on the output meters. Mix lives in Out.",
                            shellWidth (width), shellHeight (height));
        auto& tone = s.make<Knob> (page.parameter ("reverb_tone"), "Tone", refined::medium,
                                   [] (double x) { return valueText::frequency (x); });
        auto& lowCut = s.make<staple::ParameterRing> (tone.knob(), page.parameter ("reverb_lowcut"));
        reverbControls::configureTone (tone, lowCut);
        const auto bounds = reverbControls::stripBounds ({ 0, 0, width, height }, tone, refined::wheelCompact);
        const int line = staple::ControlStrip::displayBottom (bounds, refined::wheelCompact);
        const int displayWidth = width - t::layout::meterWidth - t::layout::gap;
        auto& view = s.make<ReverbVisualizer> (ReverbVisualizer::Parameters {
            page.parameter ("pre_delay_ms"), page.parameter ("decay"), page.parameter ("reverb_tone"),
            page.parameter ("character"), page.parameter ("size"), page.parameter ("distance"),
            page.parameter ("reverb_width"), page.parameter ("low_decay"), page.parameter ("high_decay") }, true);
        s.place (view, { 0, 0, displayWidth, line });
        view.setCoveredBottom (staple::ControlStrip::coveredDisplay (refined::wheelCompact));
        auto& freeze = freezeButton (page, s, "reverb_freeze", view.freezeTarget(),
                                     "Hold the current tail and block new input.");
        keyListenButton (page, s, view, "reverb_key");
        hostTempo (page, s, view, freeze.getBounds());
        auto& layers = s.make<juce::Component>();
        layers.setInterceptsMouseClicks (false, true);
        s.place (layers, { 0, 0, displayWidth, bounds.getY() });
        auto& post = frequencyLayers (page, s, layers, view.keyListenTarget().getRight() + 50, analysis);
        layers.setVisible (false);
        view.onViewPicked = [&view, &layers] (int index) {
            const auto next = static_cast<ReverbVisualizer::View> (index);
            view.setView (next);
            layers.setVisible (next == ReverbVisualizer::View::frequency);
        };
        auto& feed = s.make<ReverbPreview> (view, page.processor, layers, post, analysis);
        studyMeter (s, width, bounds.getY(), feed.field.output, page.processor.wetListen);
        auto& panel = s.make<staple::ControlStrip>();
        s.place (panel, bounds);
        auto& wheel = decayWheel (page, s);
        s.place (wheel, {});
        s.setHoverTarget (wheel.knob());
        auto dial = [&] (const char* id, const char* label, Icon icon, const char* help, Knob::Reading format,
                         float diameter = refined::small) -> Knob& {
            auto& k = s.make<Knob> (page.parameter (id), label, diameter, std::move (format), help);
            k.setLook (staple::Knob::Look::refined, icon);
            s.place (k, {});
            return k;
        };
        auto& pre = dial ("pre_delay_ms", "Pre-delay", Icon::predelay, "Set the gap before the space starts.", {});
        auto& shimmer = dial ("reverb_shimmer", "Shimmer", Icon::shimmer, "Set the amount of pitch-shifted reverb.", percent);
        auto& distance = dial ("distance", "Distance", Icon::distance, "Move the source nearer or farther away.", percent, refined::medium);
        s.place (tone, {});
        s.place (lowCut, {});
        auto& character = dial ("character", "Character", Icon::character, "Move from clean to lively to chorus.", percent);
        auto& stereo = dial ("reverb_width", plugkit::ui::WetGateBinding::widthCaption, Icon::width, "Set wet width from mono through natural stereo at 100% to extra width at 150%.", percent);
        auto ring = [&] (Knob& k, const char* id, const char* help) -> staple::ParameterRing& {
            auto& r = s.make<staple::ParameterRing> (k.knob(), page.parameter (id));
            r.setStyle (staple::ParameterRing::Style::hairline);
            staple::setHelp (r, help, page.parameter (id).getName (64));
            s.place (r, {});
            return r;
        };
        auto& pitchRing = ring (shimmer, "shimmer_pitch", "Shift the tail by -12, +7, +12, +19 or +24 semitones.");
        // The live parameter adds "st" to its names. Keep the editor's
        // compact signed readout on both the live and standalone studies.
        pitchRing.textFromValueFunction = [&interval = page.parameter ("shimmer_pitch")] (double index) {
            const auto name = interval.getText (interval.convertTo0to1 (static_cast<float> (index)), 32);
            return name.upToFirstOccurrenceOf (" st", false, true).replaceCharacter ('-', juce::juce_wchar (0x2212));
        };
        pitchRing.spokenValue = pitchRing.textFromValueFunction;
        staple::useSemitoneEntry (pitchRing);
        auto& duck = ring (stereo, "reverb_duck", "Lower the reverb while the selected key plays.");
        WetGateBinding::configureWidth (stereo, duck);
        feed.duckRing = &duck;
        auto& preSync = s.make<staple::IconButton> ("Sync", Icon::note);
        s.make<std::unique_ptr<juce::ButtonParameterAttachment>> (timeEffect::bindSync (preSync, page.parameter ("reverb_sync"), timeEffect::Target::preDelay));
        auto& note = dynamic_cast<juce::AudioParameterChoice&> (page.parameter ("pre_delay_note"));
        s.make<juce::ParameterAttachment> (page.parameter ("reverb_sync"), [&pre, &p = page.processor] (float on) {
            const bool synced = on > 0.5f;
            auto& target = p.parameter (synced ? "pre_delay_note" : "pre_delay_ms");
            pre.retarget (target);
            timeEffect::configureTime (pre.knob(), target, synced, false);
            pre.knob().spokenValue = pre.knob().textFromValueFunction;
        }).sendInitialUpdate();
        auto update = [&view, &note, &pre, &p = page.processor] (float) {
            // ParameterAttachment may run before the APVTS raw value has been updated.
            const auto read = [&p] (const char* id) {
                auto& param = p.parameter (id);
                return param.convertFrom0to1 (param.getValue());
            };
            const bool synced = read ("reverb_sync") > 0.5f;
            const bool bypass = read ("reverb_gate_bypass") > 0.5f;
            const double holdMs = preview::gateHoldMs (read ("reverb_hold"), read ("reverb_hold_sync") > 0.5f,
                                                       juce::roundToInt (read ("reverb_hold_note")), read ("delay_tempo"));
            const double bpm = read ("delay_tempo");
            const double seconds = synced ? plugkit::noteSeconds (plugkit::noteValueAt (note.getIndex(), note.choices.size()), bpm) : 0.0;
            timeEffect::showTimeHelp (pre.knob(), "Gap before the space", seconds > 2.0, 2.0, seconds);
            // As in Reverb1's engine, the integer part names the base room.
            // Only a fully blended Plate uses the Plate pattern.
            view.setOptions ({ .space = static_cast<ReverbVisualizer::Space> (static_cast<int> (read ("reverb_space"))),
                               .freeze = read ("reverb_freeze") > 0.5f, .gateOn = ! bypass && read ("reverb_gate") > 0.5f,
                               .gateAuto = read ("reverb_gate_auto") > 0.5f, .gateHoldMs = holdMs,
                               .gateReleaseMs = read ("reverb_release"), .gateThresholdDb = read ("reverb_threshold"),
                               .shimmer = read ("reverb_shimmer") / 100.0, .duck = bypass ? 0.0 : read ("reverb_duck") / 100.0,
                               .preDelayNote = synced ? &note : nullptr, .bpm = bpm });
        };
        for (auto id : { "reverb_space", "reverb_sync", "reverb_freeze", "reverb_shimmer", "reverb_duck", "reverb_gate",
                         "reverb_gate_auto", "reverb_gate_bypass", "reverb_threshold", "reverb_hold", "reverb_release",
                         "reverb_hold_sync", "reverb_hold_note", "pre_delay_note", "delay_tempo" })
            s.make<juce::ParameterAttachment> (page.parameter (id), update);
        update (0);
        auto& card = s.make<staple::SlideOutPanel> (-60, 0, "Gate Release", "RELEASE", "", "");
        auto& gate = s.make<staple::IconButton> ("Gate", Icon::power);
        s.stage().addChildComponent (card);
        auto& tab = s.make<staple::SectionTab> ("Gate");
        tab.isOn = [&p = page.processor] { return p.parameter ("reverb_gate").getValue() > 0 && p.parameter ("reverb_gate_bypass").getValue() < 0.5f; };
        for (auto id : { "reverb_gate_bypass", "reverb_gate" })
            s.make<juce::ParameterAttachment> (page.parameter (id), [&tab] (float) { tab.repaint(); });
        plugkit::ui::WetGateBinding::attachTab (tab, card, view);
        s.place (tab, {});
        const auto column = reverbControls::layOut (panel, wheel, shimmer, distance, tone, character, stereo,
                                                   pitchRing, lowCut, duck, tab);
        pre.alignInColumn (column, column.getY(), column.getBottom());
        s.place (preSync, staple::Wheel::cornerBounds (pre.knob(), s.stage(), staple::Wheel::Corner::upperRight));
        auto* frame = page.hasLiveEditor ? nullptr : &mountStudy (page, s, "reverb1", &feed.field.output);
        auto& edits = frame ? frame->session.editHistory() : studyEdits (page, s);
        card.threshold().readLevel = [&feed] { return feed.keyDb; };
        if (page.state == State::hover)
        {
            s.setHoverTarget (tab.face());
            s.setOnShown ([&tab] { tab.setOpen (true); });
        }
        auto& binding = bindWetGate (page, s, card, gate, edits, "reverb_");
        binding.bindSectionBypass (page.parameter ("reverb_gate_bypass"), duck);
        if (frame) fitStudy (s, *frame, width, height);
        else fitLinkedStudy (s, width, height);
    }
    {
        auto& s = page.add ("reverb1   /   Frequency", "ui/plugkit/ui/eq/EqDisplay.h + DecayResponse.h",
                        "Hover a node to edit its values. Double-click in Tone & EQ to add a band. Select Decay EQ to adjust crossover frequencies and duration multipliers.", 670, 310);
        frequencyLayers (page, s, s.stage(), 0, analysis);
    }
    {
        auto& s = page.add ("reverb1   /   Decay", controls + "Wheel.h + ValueText.h",
                            "Turn Decay to its 20 second endpoint for Infinite. Change the space using the dots.", 286, 260);
        auto& wheel = decayWheel (page, s);
        s.place (wheel, juce::Rectangle<int> (wheel.idealWidth(), wheel.idealHeight()).withCentre ({ 143, 130 }));
        s.setHoverTarget (wheel.knob());
    }
    {
        auto& s = page.add ("reverb1   /   Field floor", "ui/plugkit/ui/FieldFloor.h",
                            "The grid, input and Width guides. Drag either arrow in the Field view above to adjust Width.", 440, 220);
        auto& view = s.make<Painted> ([&s] (juce::Graphics& g, juce::Rectangle<int> area) {
            FieldFloor floor;
            floor.setArea (area.toFloat());
            floor.setTimeScale (4.0, 8.0);
            floor.paintGrid (g);
            floor.paintDepthMarks (g, { { 1.0, "500 ms" }, { 2.0, "1 s" }, { 4.0, "2 s" }, { 8.0, "4 s" } });
            floor.paintInput (g, -12.0);
            floor.paintWidth (g, false, false, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        s.place (view, s.stageBounds());
        s.setFixed (true);
    }
    {
        auto& s = page.add ("reverb1   /   Decay response", "ui/plugkit/ui/DecayResponse.h",
                            "A 2.4 second tail with longer bass decay and shorter treble decay.", 440, 220);
        auto& response = s.make<DecayResponse>();
        response.setDecay ([] (double hz) { return DecayResponse::tankDecaySeconds (hz, 2.4, 1.5, 0.55); });
        response.setSize (440, 220);
        auto& view = s.make<Painted> ([&s, &response] (juce::Graphics& g, juce::Rectangle<int>) {
            response.paint (g, staple::LookAndFeel::accent (s, colour::curveMain));
        });
        s.place (view, s.stageBounds());
        s.setFixed (true);
    }
}
} // namespace gallery::catalogue
