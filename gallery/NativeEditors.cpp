#include "NativeEditors.h"
#include "EditorPreview.h"

namespace gallery
{
using Processor = std::unique_ptr<juce::AudioProcessor>;

namespace
{
using Parameter = juce::RangedAudioParameter;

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

// No device or host installation. A fixed stereo loop and an offbeat key
// pass through the product's processBlock, including its meters and analyzer.
class Playback final : private juce::Timer, private juce::AudioPlayHead
{
public:
    Playback (GalleryProcessor& studies, const juce::String& name)
        : gallery (studies), delay (name == "delay1")
    {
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
        processor = delay ? make_delay1 (folder) : make_comp1 (folder);
        processor->setPlayHead (this);
        processor->setRateAndBufferSizeDetails (rate, block);
        processor->prepareToPlay (rate, block);
        buffer.setSize (std::max (processor->getTotalNumInputChannels(), processor->getTotalNumOutputChannels()), block);
        editor.reset (processor->createEditorAndMakeActive());
    }

    ~Playback() override
    {
        stopTimer();
        links.clear();
        editor.reset();
        processor->setPlayHead (nullptr);
        processor->releaseResources();
        processor.reset();
        if (scratch != juce::File()) scratch.deleteRecursively();
    }

    void start()
    {
        if (isTimerRunning()) return;
        const auto link = [this] (const juce::String& id, const juce::String& study, bool invert = false) {
            auto* target = gallery.parameterState().getParameter (study);
            for (auto* p : processor->getParameters())
                if (auto* param = dynamic_cast<Parameter*> (p); param && param->paramID == id && target)
                {
                    links.push_back (std::make_unique<Link> (*param, *target, copying, invert));
                    return;
                }
            juce::Logger::writeToLog ("Missing editor binding " + id + " / " + study);
            jassertfalse;
        };
        link ("global_bypass", "bypass");
        for (const auto* id : { "output_gain", "output_pan", "auto_gain", "phase_invert" }) link (id, id);
        if (delay)
        {
            for (const auto* id : { "delay_mode", "feedback", "mix", "width", "tap_count" }) link (id, id);
            for (const auto* id : { "style", "sync", "drive", "wow", "diffuse", "resonance", "tone", "duck", "gate_threshold",
                                    "cross", "feel", "spread", "pitch", "taps" })
                link (id, juce::String ("delay_") + id);
            link ("low_cut", "lowcut");
            link ("note_left", "echo_note");
            link ("note_right", "echo_right");
            link ("time_left", "echo_ms");
            link ("time_right", "echo_right_ms");
            link ("gate", "gate_on");
            link ("gate_release", "delay_release");
            link ("key_source", "delay_key");
            link ("time_change", "delay_change");
            link ("start_side", "delay_start");
            link ("pitch_in_loop", "delay_loop");
            link ("pitch_mirror", "delay_mirror");
            for (int i = 0; i < plugkit::maxTaps; ++i)
                for (const auto* suffix : { "_time", "_level", "_pan" })
                    link ("tap" + juce::String (i + 1) + suffix, "tap_" + juce::String (i) + suffix);
        }
        else
        {
            for (const auto* id : { "style", "threshold", "range", "colour", "drive", "gate_range", "gate_attack", "gate_hold", "gate_release" })
                link (id, juce::String ("comp_") + id);
            for (const auto* id : { "comp", "ratio", "knee", "attack", "release", "hold", "auto_release", "saturation", "gate_threshold", "comp_follow" })
                link (id, id);
            link ("gate", "gate_on");
            link ("saturation_position", "comp_position");
            link ("stereo_placement", "comp_placement");
            link ("stereo_link", "comp_link");
            link ("detection_source", "comp_key");
            link ("detection_high_pass_on", "hp_bypass", true);
            link ("detection_low_pass_on", "lp_bypass", true);
            link ("detection_band_on", "band3_bypass", true);
            link ("detection_high_pass_frequency", "detect_low");
            link ("detection_low_pass_frequency", "detect_high");
            link ("detection_band_frequency", "band3_frequency");
            link ("detection_band_gain", "band3_gain");
            link ("detection_band_q", "band3_q");
        }
        for (auto& binding : links) binding->fromProduct.sendInitialUpdate();
        timerCallback();
        startTimerHz (30);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor;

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
    void timerCallback() override
    {
        if (delay)
        {
            tempo = gallery.parameterState().getRawParameterValue ("delay_tempo")->load();
            const bool frozen = delayFrozen (*processor);
            const bool study = gallery.parameter ("delay_freeze").getValue() > 0.5f;
            if (frozen != lastFreeze)
                gallery.set ("delay_freeze", frozen ? 1.0f : 0.0f);
            else if (study != lastFreeze)
                setDelayFrozen (*processor, study);
            lastFreeze = delayFrozen (*processor);
        }
        constexpr auto tau = juce::MathConstants<double>::twoPi;
        for (int run = 0; run < 4; ++run)
        {
            buffer.clear();
            for (int i = 0; i < block; ++i)
            {
                const double t = static_cast<double> (samples + i) / rate;
                const double beat = std::fmod (t, 0.5);
                const double env = std::exp (-beat * (delay ? 24 : 7)) * std::min (1.0, beat * 800);
                const auto tone = [t] (double hz) { return std::sin (tau * hz * t); };
                const double common = 0.45 * tone (110) + 0.24 * tone (330) + 0.12 * tone (990);
                buffer.setSample (0, i, static_cast<float> (env * (common + 0.1 * tone (5300))));
                buffer.setSample (1, i, static_cast<float> (env * (0.75 * common + 0.15 * tone (2200))));
                const float key = static_cast<float> (0.7 * tone (90) * std::exp (-18 * std::fmod (t + 0.25, 0.5)));
                for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.setSample (ch, i, key);
            }
            midi.clear();
            processor->processBlock (buffer, midi);
            samples += block;
        }
    }

    static constexpr double rate = 48000;
    static constexpr int block = 400;
    GalleryProcessor& gallery;
    bool delay, copying = false, lastFreeze = false;
    double tempo = 120;
    juce::int64 samples = 0;
    juce::File scratch;
    Processor processor;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::vector<std::unique_ptr<Link>> links;
};
} // namespace

void addNativeEditor (PageContext& page, const juce::String& product)
{
    auto playback = std::make_shared<Playback> (page.processor, product);
    auto& editor = *playback->editor;
    const int width = std::min (page.availableWidth, editor.getWidth());
    const float scale = width == editor.getWidth() ? 1.0f : static_cast<float> (width - 1) / static_cast<float> (editor.getWidth());
    const int height = juce::roundToInt (std::ceil (static_cast<float> (editor.getHeight()) * scale));
    auto& card = page.add (product + "   /   Live editor", "Production editor and processor",
                           "The plugin processes a silent stereo loop and offbeat sidechain. Presets and settings stay in the Gallery. Related controls below share edits.",
                           width, height);
    card.keep (playback);
    auto& canvas = card.make<preview::Frame::Canvas>();
    auto& viewport = card.make<juce::Viewport>();
    editor.setTransform (juce::AffineTransform::scale (scale));
    canvas.addAndMakeVisible (editor);
    canvas.childBoundsChanged (&editor);
    viewport.setViewedComponent (&canvas, false);
    card.place (viewport, card.stageBounds());
    card.setHoverTarget (editor);
    card.setOnShown ([playback] { playback->start(); });
    card.onPalette = [&editor, &card] { preview::PreviewShell::applyPalette (editor, card.getLookAndFeel()); };
    card.onPalette();
}
} // namespace gallery
