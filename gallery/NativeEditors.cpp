#include "NativeEditors.h"
#include "EditorPreview.h"
#include "plugkit/ui/staple/controls/Overlay.h"
#if defined (PLUGKIT_GALLERY_NOISE1)
#include "NoisePreview.h"
#endif

namespace gallery
{
#define GALLERY_PRODUCT(name) extern const Product product_##name;
#include "Products.inc"
#undef GALLERY_PRODUCT

const Product* findProduct (const juce::String& slug)
{
    static const Product* const products[] {
#define GALLERY_PRODUCT(name) &product_##name,
#include "Products.inc"
#undef GALLERY_PRODUCT
    };
    for (auto* product : products)
        if (slug == product->name) return product;
    return nullptr;
}

namespace
{
using Parameter = juce::RangedAudioParameter;

// Keep the same gesture boundaries across the two processors. This lets
// the live editor group a drag or overlapping changes into one undo step.
struct StudyGesture final : juce::AudioProcessorParameter::Listener
{
    StudyGesture (Parameter& source, Parameter& target, std::function<void (bool)> action)
        : example (source), product (target), boundary (std::move (action))
    {
        example.addListener (this);
    }
    ~StudyGesture() override
    {
        example.removeListener (this);
        if (active) parameterGestureChanged (0, false);
    }

    void parameterValueChanged (int, float) override {} // Link or a product-specific mapping handles values.
    void parameterGestureChanged (int, bool starting) override
    {
        if (std::exchange (active, starting) == starting) return;
        if (starting)
        {
            if (boundary) boundary (true);
            product.beginChangeGesture();
        }
        else
        {
            product.endChangeGesture();
            if (boundary) boundary (false);
        }
    }

    Parameter& example;
    Parameter& product;
    std::function<void (bool)> boundary;
    bool active = false;
};

// The studies may use different skews. Exchange plain parameter units and
// suppress the return trip, including any secondary writes from a macro.
struct Link
{
    Link (Parameter& product, Parameter& example, bool& copying, bool inverted)
        : fromProduct (product, [&example, &copying, inverted] (float v) { copy (example, v, copying, inverted); }),
          fromExample (example, [&product, &copying, inverted] (float v) { copy (product, v, copying, inverted); }) {}

    static void copy (Parameter& target, float value, bool& copying, bool inverted)
    {
        if (copying) return;
        const juce::ScopedValueSetter<bool> guard (copying, true);
        const auto next = target.convertTo0to1 (inverted ? 1.0f - value : value);
        if (! juce::approximatelyEqual (next, target.getValue()))
            target.setValueNotifyingHost (next);
    }
    juce::ParameterAttachment fromProduct, fromExample;
};

// No device or host installation. A generated loop and an offbeat key
// pass through the product's processBlock, including its meters and analyzer.
class Playback final : private juce::Timer, private juce::AudioPlayHead
{
public:
    explicit Playback (LiveStudies& live)
        : definitions (live), gallery (*live.studies), factory (live.factory), name (factory.name), delay (name == "delay1"),
          processor (live.instance.processor), tempo (live.instance.tempo)
    {
        if (delay || name == "reverb1")
            gallery.set ("delay_tempo", static_cast<float> (tempo));
        if (auto* bus = processor->getBus (true, 1); bus && ! bus->isEnabled())
            live.instance.send = GalleryProcessor::Send::disconnected;
        gallery.sidechain = static_cast<int> (live.instance.send);
        momentary = factory.momentary (*processor);
        processor->setPlayHead (this);
        processor->setRateAndBufferSizeDetails (rate, block);
        processor->prepareToPlay (rate, block);
        buffer.setSize (std::max (processor->getTotalNumInputChannels(), processor->getTotalNumOutputChannels()), block);
        editor.reset (processor->createEditorAndMakeActive());
    }

    ~Playback() override
    {
        stopTimer();
        extra.gestures.clear();
        gallery.wetListen = false;
        extra.attachments.clear();
        links.clear();
        processor->editorBeingDeleted (editor.get());
        editor.reset();
        processor->setPlayHead (nullptr);
        processor->releaseResources();
        if (momentary.write) momentary.write (false);
        // A held audition may end during teardown, after the last timer sync.
        if (name == "gate1") gallery.set ("gate_listen", 0.0f);
    }

    // Playback and the selector both run on the message thread. Only an
    // actual bus change needs host preparation. Muting a send keeps the
    // transport, tails, editor and Undo history intact.
    void routeSidechain (int choice)
    {
        auto* bus = processor->getBus (true, 1);
        if (! bus) return;
        const auto send = static_cast<GalleryProcessor::Send> (choice);
        const bool connected = send != GalleryProcessor::Send::disconnected;
        if (bus->isEnabled() != connected)
        {
            processor->releaseResources();
            const bool changed = bus->enable (connected);
            processor->prepareToPlay (rate, block);
            buffer.setSize (std::max (processor->getTotalNumInputChannels(), processor->getTotalNumOutputChannels()), block);
            if (! changed) return;
        }
        definitions.instance.send = send;
        gallery.sidechain = choice;
    }

    void start()
    {
        if (isTimerRunning()) return;
        for (const auto& [id, binding] : definitions.bindings)
        {
            if (auto* target = gallery.parameterState().getParameter (id))
            {
                extra.forwardGesture (*target, binding.product);
                links.push_back (std::make_unique<Link> (binding.product, *target, copying, binding.inverted));
            }
        }
        for (auto& binding : links) binding->fromProduct.sendInitialUpdate();
        if (factory.connect) factory.connect (*processor, gallery, extra);
        if (momentary.write)
        {
            // A study press and its release can both occur between playback
            // ticks. Deliver each edge, just as the production button does.
            extra.attachments.push_back (std::make_unique<juce::ParameterAttachment> (
                gallery.parameter (monitorId()), [this] (float value) {
                    const bool active = value > 0.5f;
                    if (! reflectingMonitor && active != momentary.read()) momentary.write (active);
                }));
        }
        timerCallback();
        startTimerHz (30);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::function<void()> fitEditor;
#if defined (PLUGKIT_GALLERY_NOISE1)
    std::unique_ptr<NoisePreview> noise;
#endif

private:
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (true);
        info.setTimeInSamples (samples);
        info.setTimeInSeconds (static_cast<double> (samples) / rate);
        info.setBpm (tempo);
        info.setPpqPosition (static_cast<double> (samples) / rate * tempo / 60.0);
        return info;
    }
    const char* monitorId() const
    {
        return name == "gate1" ? "gate_listen" : delay ? "delay_freeze" : "reverb_freeze";
    }

    void timerCallback() override
    {
        if (fitEditor) fitEditor();
#if defined (PLUGKIT_GALLERY_NOISE1)
        if (noise) noise->update (rate, block);
#endif
        if (extra.refresh) extra.refresh();
        if (delay || name == "reverb1")
            tempo = gallery.parameterState().getRawParameterValue ("delay_tempo")->load();
        if (momentary.read)
        {
            const bool active = momentary.read();
            if (active != (gallery.parameter (monitorId()).getValue() > 0.5f))
            {
                const juce::ScopedValueSetter<bool> guard (reflectingMonitor, true);
                gallery.set (monitorId(), active ? 1.0f : 0.0f);
            }
        }
        // Short drum hits leave time for Gate to close and for effects to ring
        // out. Alternate harder and softer peaks to exercise Limiter recovery.
        const double fall = delay || name == "reverb1" || name == "gate1" ? 24 : 7;
        const int mainInputs = processor->getMainBusNumInputChannels();
        const int totalInputs = processor->getTotalNumInputChannels();
        const bool pulse = gallery.send() == GalleryProcessor::Send::offbeat && totalInputs > mainInputs;
        const bool limiting = name == "limiter1";
        const bool compressor = name == "comp1";
        constexpr auto tau = juce::MathConstants<double>::twoPi;
        for (int run = 0; run < 4; ++run)
        {
            // Six-second phrases keep the rhythm identical across a 12 dB recording-level change.
            const double phraseGain = compressor && (samples / (6 * static_cast<int> (rate))) % 2 != 0 ? 0.25 : 1.0;
            // Give the three-second loudness window quieter and louder passages.
            // Preserve alternating accents for inspecting individual hits in Level.
            constexpr double phrases[] { 1.0, 0.50, 0.78, 1.0, 0.38, 0.65, 0.90, 0.55 };
            const auto phrase = static_cast<std::size_t> (samples / (4 * static_cast<int> (rate))) % std::size (phrases);
            const double level = limiting ? phrases[phrase] * (samples / (static_cast<int> (rate) / 2) % 2 == 0 ? 1.9 : 1.1)
                                          : phraseGain;
            buffer.clear();
#if defined (PLUGKIT_GALLERY_NOISE1)
            if (noise)
            {
                if (! gallery.silentNoiseInput) noise->fill (buffer, samples, rate);
            }
            else
#endif
            for (int i = 0; i < block; ++i)
            {
                const double t = static_cast<double> (samples + i) / rate;
                const double beat = std::fmod (t, 0.5);
                const double env = level * std::exp (-beat * fall) * std::min (1.0, beat * 800);
                const auto tone = [t] (double hz) { return std::sin (tau * hz * t); };
                const double common = 0.45 * tone (110) + 0.24 * tone (330) + 0.12 * tone (990);
                buffer.setSample (0, i, static_cast<float> (env * (common + 0.1 * tone (5300))));
                if (mainInputs > 1)
                    buffer.setSample (1, i, static_cast<float> (env * (0.75 * common + 0.15 * tone (2200))));
                if (pulse)
                {
                    const float key = static_cast<float> (0.7 * tone (90) * std::exp (-18 * std::fmod (t + 0.25, 0.5)));
                    for (int ch = mainInputs; ch < totalInputs; ++ch) buffer.setSample (ch, i, key);
                }
            }
            midi.clear();
            processor->processBlock (buffer, midi);
            samples += block;
        }
    }

    static constexpr double rate = 48000;
    static constexpr int block = 400;
    LiveStudies& definitions;
    GalleryProcessor& gallery;
    const Product& factory;
    const juce::String name;
    Momentary momentary;
    bool delay, copying = false, reflectingMonitor = false;
    Processor& processor;
    double& tempo;
    juce::int64 samples = 0;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::vector<std::unique_ptr<Link>> links;
    StudyBindings extra;
};
} // namespace

void StudyBindings::forwardGesture (Parameter& example, Parameter& product, std::function<void (bool)> boundary)
{
    gestures.push_back (std::make_unique<StudyGesture> (example, product, std::move (boundary)));
}

LiveStudies::LiveStudies (const Product& product, LiveSessions* sessions)
    : factory (product), instance (sessions ? sessions->products[product.name] : standalone)
{
    const juce::String name (factory.name);
    auto& processor = instance.processor;
    if (! processor)
    {
        auto& scratch = instance.scratch;
        auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                .getChildFile ("PlugKit Gallery").getChildFile (name);
        // Snapshot runs always start from factory defaults and leave preferences alone.
        const auto args = juce::JUCEApplication::getCommandLineParameterArray();
        if (args.contains ("--verify-editors") || args.contains ("--render"))
        {
            scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getNonexistentChildFile ("PlugKit-" + name, "", true);
            folder = scratch;
        }
        processor = factory.create (folder);
    }
    // The previous page has released the processor. Change only its main
    // buses, keeping the host key bus, parameter values and Undo history.
    const bool mono = sessions && sessions->monoInput;
    if (mono != (processor->getMainBusNumInputChannels() == 1))
    {
        auto layout = processor->getBusesLayout();
        layout.inputBuses.set (0, mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        layout.outputBuses.set (0, layout.getMainInputChannelSet());
        if (! processor->checkBusesLayoutSupported (layout))
            layout.outputBuses.set (0, juce::AudioChannelSet::stereo());
        if (! processor->setBusesLayout (layout))
            juce::Logger::writeToLog (name + " rejected the Gallery bus layout");
    }

    const auto link = [&] (const juce::String& id, const juce::String& study, bool invert = false) {
        for (auto* p : processor->getParameters())
            if (auto* param = dynamic_cast<Parameter*> (p); param && param->paramID == id)
            {
                if (bindings.emplace (study, Binding { *param, invert }).second) return;
                break;
            }
        complete = false;
        juce::Logger::writeToLog (name + " missing or duplicate editor binding " + id + " / " + study);
        jassertfalse;
    };
    link ("global_bypass", "bypass");
    for (const auto* id : { "input_gain", "input_pan", "output_gain", "output_pan", "pan_mode", "phase_invert", "mix" })
        link (id, id);
    if (name != "limiter1") link ("auto_gain", "auto_gain");
    if (name == "delay1")
    {
        for (const auto* id : { "delay_mode", "feedback", "width", "tap_count" }) link (id, id);
        for (const auto* id : { "style", "sync", "drive", "wow", "diffuse", "resonance", "tone", "duck", "gate_threshold",
                                "cross", "feel", "spread", "pitch", "taps" })
            link (id, juce::String ("delay_") + id);
        link ("low_cut", "lowcut");
        link ("note_left", "echo_note");
        link ("note_right", "echo_right");
        link ("time_left", "echo_ms");
        link ("time_right", "echo_right_ms");
        link ("gate", "gate_on");
        link ("gate_auto", "delay_gate_auto");
        for (const auto* id : { "hold", "hold_sync", "hold_note", "release" })
            link (juce::String ("gate_") + id, juce::String ("delay_") + id);
        link ("key_source", "delay_key");
        link ("time_change", "delay_change");
        link ("start_side", "delay_start");
        link ("pitch_in_loop", "delay_loop");
        link ("pitch_mirror", "delay_mirror");
        for (int i = 0; i < plugkit::maxTaps; ++i)
            for (const auto* suffix : { "_time", "_level", "_pan" })
                link ("tap" + juce::String (i + 1) + suffix, "tap_" + juce::String (i) + suffix);
    }
    else if (name == "comp1")
    {
        for (const auto* id : { "character", "colour", "colour_enabled", "attack", "release", "hold" })
            link (id, juce::String ("comp_") + id);
        for (const auto* id : { "knee", "auto_release", "ratio" })
            link (id, id);
        link ("stereo_placement", "comp_placement");
        link ("detection_source", "comp_key");
        link ("detection_high_pass_on", "comp_hp_on");
        link ("detection_low_pass_on", "comp_lp_on");
        link ("detection_high_pass_frequency", "comp_hp_frequency");
        link ("detection_low_pass_frequency", "comp_lp_frequency");
        link ("detection_high_pass_slope", "comp_hp_slope");
        link ("detection_low_pass_slope", "comp_lp_slope");
        for (auto field : { "on", "shape", "frequency", "gain", "q" })
            link (juce::String ("detection_band_") + field, juce::String ("comp_band_") + field);
    }
    else if (name == "eq1")
    {
        // The fixed band exercises use intentional cuts and boosts. Keep
        // those independent so the real EQ can open flat and add bands.
        link ("gain_scale", "gain_scale");
    }
    else if (name == "gate1")
    {
        for (const auto* id : { "gate_mode", "gate_knee" }) link (id, id);
        for (const auto* id : { "threshold", "hysteresis", "range", "attack", "hold", "release" }) link (juce::String ("gate_") + id, id);
        link ("detection_source", "gate_key");
        link ("gate_lookahead", "gate_ahead");
        link ("gate_lookahead_on", "gate_ahead_on");
        link ("key_filter_slope", "gate_slope");
        link ("key_high_pass", "gate_hp");
        link ("key_high_pass_on", "gate_hp_on");
        link ("key_low_pass", "gate_lp");
        link ("key_low_pass_on", "gate_lp_on");
    }
    else if (name == "limiter1")
    {
        for (const auto* id : { "gain", "style", "target", "custom_target", "attack", "release" })
            link (id, juce::String ("limiter_") + id);
        for (const auto* id : { "ceiling", "auto_release", "transient_link", "release_link", "lookahead",
                                "inflate_effect", "inflate_curve", "clip", "true_peak", "dc_filter", "dither", "oversampling" })
            link (id, id);
        link ("noise_shaping", "shaping");
    }
    else if (name == "reverb1")
    {
        for (const auto* id : { "decay", "size", "character", "distance", "low_decay", "high_decay",
                                "shimmer_pitch", "pre_delay_note" }) link (id, id);
        for (const auto* id : { "space", "tone", "width", "shimmer", "duck", "gate", "gate_auto" })
            link (id, juce::String ("reverb_") + id);
        for (const auto* id : { "threshold", "hold", "hold_sync", "hold_note", "release" })
            link (juce::String ("gate_") + id, juce::String ("reverb_") + id);
        link ("pre_delay", "pre_delay_ms");
        link ("pre_delay_sync", "reverb_sync");
        link ("low_cut", "reverb_lowcut");
        link ("low_decay_frequency", "low_decay_hz");
        link ("high_decay_frequency", "high_decay_hz");
        link ("key_source", "reverb_key");
        link ("duck_gate_bypass", "reverb_gate_bypass");
        for (int i = 2; i <= 5; ++i)
            for (const auto* field : { "in_use", "bypass", "shape", "frequency", "gain", "q", "slope" })
            {
                const auto id = "band" + juce::String (i) + "_" + field;
                link (id, id);
            }
    }

    studies = std::make_unique<GalleryProcessor> ([this] (GalleryProcessor::Param example) -> GalleryProcessor::Param {
        const auto it = bindings.find (example->paramID);
        if (it == bindings.end()) return example;
        auto& source = it->second.product;
        const juce::ParameterID id { example->paramID, 1 };
        const auto title = example->getName (128);
        const auto initial = source.convertFrom0to1 (source.getDefaultValue());
        if (dynamic_cast<juce::AudioParameterBool*> (example.get()))
            return std::make_unique<juce::AudioParameterBool> (id, title, (initial > 0.5f) != it->second.inverted);
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&source))
            return std::make_unique<juce::AudioParameterChoice> (id, title, choice->choices, juce::roundToInt (initial));
        const auto& range = source.getNormalisableRange();
        if (dynamic_cast<juce::AudioParameterInt*> (example.get()))
            return std::make_unique<juce::AudioParameterInt> (id, title, juce::roundToInt (range.start), juce::roundToInt (range.end),
                                                              juce::roundToInt (initial));
        return std::make_unique<juce::AudioParameterFloat> (id, title, range, initial, juce::AudioParameterFloatAttributes()
            .withLabel (source.getLabel())
            .withStringFromValueFunction ([&source] (float v, int max) { return source.getText (source.convertTo0to1 (v), max); })
            .withValueFromStringFunction ([&source] (const juce::String& text) { return source.convertFrom0to1 (source.getValueForText (text)); }));
    }, name == "noise1" ? GalleryProcessor::Output::noise : GalleryProcessor::Output::full);
}

std::unique_ptr<LiveStudies> makeLiveStudies (const juce::String& name, LiveSessions* sessions)
{
    if (const auto* product = findProduct (name))
        return std::make_unique<LiveStudies> (*product, sessions);
    return {};
}

namespace
{
// Crop only the presentation. Keep each footer, its help watcher and keyboard
// handlers inside the production editor. Its popovers need the entire stack.
struct FooterRow final : private juce::ComponentListener, private juce::KeyListener
{
    explicit FooterRow (const juce::String& slug, LiveSessions* sessions, std::function<void()> layout)
        : live (makeLiveStudies (slug, sessions)), reflow (std::move (layout))
    {
        layer.setName (slug + " footer comparison");
        layer.setInterceptsMouseClicks (false, true);
        layer.addAndMakeVisible (label);
        label.setInterceptsMouseClicks (false, false);
        label.setFont (staple::font (staple::tokens::size::fs4, staple::Weight::semiBold));
        label.setText (slug + (live ? "" : "   /   Production editor unavailable"), juce::dontSendNotification);
        if (! live) return;

        // Playback prepares the real processor. Do not start its signal timer.
        playback = std::make_unique<Playback> (*live);
        auto& editor = static_cast<plugkit::ui::EditorShell&> (*playback->editor);
        auto& help = editor.helpStrip();
        auto& content = *help.getParentComponent();
        for (auto* c : content.getChildren())
            if (auto* bar = dynamic_cast<plugkit::ui::PluginFooter*> (c)) footer = bar;
            else if (c != &help) c->setEnabled (false); // Keep clipped controls out of Tab order.
        jassert (footer != nullptr);
        staple::unmarkOverlayLayer (content);
        staple::markOverlayLayer (layer);
        layer.setLookAndFeel (&editor.getLookAndFeel());
        layer.addAndMakeVisible (crop);
        crop.addAndMakeVisible (editor);
        layer.addComponentListener (this);
        layer.addKeyListener (this);
        help.addComponentListener (this);
        editor.addComponentListener (this);
    }

    ~FooterRow() override
    {
        if (! playback) return;
        if (tray) tray->removeComponentListener (this);
        layer.removeComponentListener (this);
        layer.removeKeyListener (this);
        auto& editor = static_cast<plugkit::ui::EditorShell&> (*playback->editor);
        editor.removeComponentListener (this);
        editor.helpStrip().removeComponentListener (this);
        layer.setLookAndFeel (nullptr);
    }

    void componentMovedOrResized (juce::Component& component, bool, bool resized) override
    {
        if (resized && &component != tray.getComponent()) reflow();
    }

    void componentChildrenChanged (juce::Component&) override
    {
        for (int i = layer.getNumChildComponents(); --i >= 0;)
            if (auto* panel = dynamic_cast<staple::Popover*> (layer.getChildComponent (i)); panel && panel->isOpen())
            {
                if (tray.getComponent() == panel) return;
                if (tray) tray->removeComponentListener (this);
                tray = panel;
                panel->addComponentListener (this);
                layer.toFront (false);
                onOpen (*panel);
                return;
            }
    }

    void componentVisibilityChanged (juce::Component& component) override
    {
        // Popover hides before detaching, so JUCE skips the parent's removal notification.
        if (tray.getComponent() != &component || component.isVisible()) return;
        component.removeComponentListener (this);
        tray = nullptr;
        static_cast<plugkit::ui::EditorShell&> (*playback->editor).helpStrip().showHelpOf (nullptr);
    }

    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override
    {
        return ! crop.isParentOf (origin) && key.getModifiers().isCommandDown()
            && playback->editor->keyPressed (key);
    }

    int place (int width, int y)
    {
        const auto left = playback ? (width - playback->editor->getWidth()) / 2 : 0;
        label.setBounds (left, y, width - left, 24);
        y += label.getHeight();
        if (footer)
        {
            auto& editor = *playback->editor;
            auto& content = *footer->getParentComponent();
            for (auto* child : editor.getChildren())
                if (child != &content && dynamic_cast<juce::ResizableCornerComponent*> (child))
                    child->setVisible (false);
            const auto top = editor.getLocalArea (footer, footer->getLocalBounds()).getY();
            crop.setBounds (left, y, editor.getWidth(), editor.getHeight() - top);
            editor.setTopLeftPosition (0, -top);
            y = crop.getBottom();
        }
        return y + 10;
    }

    std::unique_ptr<LiveStudies> live;
    std::unique_ptr<Playback> playback;
    plugkit::ui::PluginFooter* footer = nullptr;
    juce::Component layer, crop;
    juce::Label label;
    std::function<void()> reflow;
    std::function<void (staple::Popover&)> onOpen;
    juce::Component::SafePointer<staple::Popover> tray;
};

struct FooterComparison final
{
    explicit FooterComparison (std::function<void()> layout) : reflow (std::move (layout)) {}
    ~FooterComparison()
    {
        if (active) active->close();
    }

    void add (const juce::String& slug, LiveSessions* sessions)
    {
        auto& row = *rows.emplace_back (std::make_unique<FooterRow> (slug, sessions, reflow));
        row.layer.setExplicitFocusOrder (static_cast<int> (rows.size()));
        row.onOpen = [this] (staple::Popover& next) {
            if (active && active.getComponent() != &next && active->isOpen()) active->close();
            active = &next;
        };
        stack.addAndMakeVisible (row.layer);
    }

    void fit (Specimen& card, juce::Component& frame, int available)
    {
        int width = staple::tokens::layout::editorLargeWidth;
        for (auto& row : rows)
            if (row->playback) width = std::max (width, row->playback->editor->getWidth());
        int height = 0;
        for (auto& row : rows) height = row->place (width, height);
        stack.setSize (width, height);
        for (auto& row : rows) row->layer.setBounds (stack.getLocalBounds());
        card.fitWindow (available, stack, frame, width, height);
    }

    juce::Component stack;
    std::vector<std::unique_ptr<FooterRow>> rows;
    juce::Component::SafePointer<staple::Popover> active;
    std::function<void()> reflow;
};
} // namespace

void addNativeFooters (PageContext& page, LiveSessions* sessions, std::function<void()> reflow)
{
    auto& card = page.add ("Production footers", "Settings follow each plugin. Audio is idle here. Open a plugin page for live metering.",
                           "Try dragging In or Out. The studies below share their own simulated limiter.", 1200, 1);
    auto& comparison = card.make<FooterComparison> (std::move (reflow));
    auto& frame = card.make<juce::Component>();
    frame.addAndMakeVisible (comparison.stack);
    card.place (frame, card.stageBounds());
    for (auto* slug : { "comp1", "gate1", "delay1", "reverb1", "eq1", "limiter1", "noise1" })
        comparison.add (slug, sessions);
    for (auto& row : comparison.rows)
        if (row->footer)
        {
            card.setHoverTarget (row->footer->outputReadout());
            break;
        }
    card.onFit = [&card, &comparison, &frame] (int available) { comparison.fit (card, frame, available); };
    card.onPalette = [&card, &comparison, sessions] {
        for (auto& row : comparison.rows)
        {
            if (! row->playback) continue;
            auto& editor = *row->playback->editor;
            if (sessions && sessions->paletteFor)
                if (auto palette = sessions->paletteFor (row->live->factory.name))
                {
                    applyGalleryPalette (editor.getLookAndFeel(), *palette);
                    row->layer.sendLookAndFeelChange();
                    continue;
                }
            preview::PreviewShell::applyPalette (editor, card.getLookAndFeel());
        }
    };
}

void addNativeEditor (PageContext& page, LiveStudies& live, std::function<void()> reflow)
{
    const juce::String product (live.factory.name);
    page.hasLiveEditor = true;
    page.liveStudies = &live;
    auto playback = std::make_shared<Playback> (live);
    if (live.instance.processor->getBus (true, 1))
        live.routeSidechain = [weak = std::weak_ptr<Playback> (playback)] (int pick) {
            if (auto active = weak.lock()) active->routeSidechain (pick);
        };
    auto& editor = *playback->editor;
    page.liveEditor = &editor;
    const auto& processor = *live.instance.processor;
    const bool mono = processor.getMainBusNumInputChannels() == 1;
    const auto format = processor.getMainBusNumOutputChannels() == 1 ? "Mono input and output" : "Mono input, stereo output";
    auto& card = page.add (product + "   /   Live editor", mono ? format : "Production editor and processor",
                           mono ? "Generated mono input. Switch to Stereo to compare the linked component studies. Your settings stay in this session." :
                           product == "comp1" ? "Try Learn on a loud phrase. With Key set to External, choose Silent above to pause Learn. Choose Offbeat to resume. Auto Threshold follows level changes continuously."
                           : product == "noise1" ? "Example supplies three seconds of noise alone during Learn. After saving a profile, choose Silence above and try Learn again. Dismiss keeps your profile. Choose Example to resume."
                           : "Generated stereo input" + juce::String (product == "limiter1" ? "" : " with a separate sidechain")
                               + ". Presets and settings stay in the Gallery. Matching controls below share edits.",
                           editor.getWidth(), editor.getHeight());
    card.keep (playback);
    auto& canvas = card.make<preview::Frame::Canvas>();
    auto& viewport = card.make<juce::Viewport>();
    canvas.addAndMakeVisible (editor);
    canvas.childBoundsChanged (&editor);
    viewport.setViewedComponent (&canvas, false);
    card.place (viewport, card.stageBounds());
    // Explicit UI zoom above 100% can scroll inside the fitted window.
    card.onFit = [&editor, &card, &viewport, &session = live.factory.session (*editor.getAudioProcessor())] (int available) {
        const auto zoom = static_cast<float> (std::max (100, session.uiScalePercent())) / 100.0f;
        const auto logical = [zoom] (int pixels) { return juce::roundToInt (static_cast<float> (pixels) / zoom); };
        card.fitWindow (available, editor, viewport, logical (editor.getWidth()), logical (editor.getHeight()));
    };
    // Let the production editor finish its resize before moving the studies.
    playback->fitEditor = [last = editor.getLocalBounds(), &editor, reflow] () mutable {
        if (last == editor.getLocalBounds()) return;
        last = editor.getLocalBounds();
        reflow();
    };
    card.setHoverTarget (editor);
    card.setOnShown ([playback] { playback->start(); });
    card.onPalette = [&editor, &card] { preview::PreviewShell::applyPalette (editor, card.getLookAndFeel()); };
    card.onPalette();
#if defined (PLUGKIT_GALLERY_NOISE1)
    if (product == "noise1")
    {
        playback->noise = std::make_unique<NoisePreview> (static_cast<noise1::PluginProcessor&> (*live.instance.processor));
        if (! mono) playback->noise->mount (page, reflow);
    }
#endif
}
} // namespace gallery
