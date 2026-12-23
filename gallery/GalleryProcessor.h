#pragma once

// The gallery's stand-in for a plugin: host parameters with a plugin's names and ranges, for the controls on its pages
// to attach to, plugkit's Output section (addOutputParameters), and an Output Level that moves by itself, so the
// meters have something to show. It processes no audio; the gallery never runs it in a host.

#include "plugkit/ui/eq/BandParameters.h"
#include "plugkit/ui/DelayVisualizer.h"
#include "plugkit/FeedbackLoop.h"
#include "plugkit/InputStage.h"
#include "plugkit/ui/ReverbSpaceText.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/OutputParameters.h"
#include "plugkit/ui/ParameterTable.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>

namespace gallery
{

inline const juce::StringArray& reverbSpaceNames()
{
    static const juce::StringArray names { "Room", "Chamber", "Hall", "Plate" };
    return names;
}

class GalleryProcessor final : public juce::AudioProcessor, public plugkit::ui::OutputLevelSource
{
public:
    using Param = std::unique_ptr<juce::RangedAudioParameter>;
    using Definition = std::function<Param (Param)>;

    enum class Output { full, gainOnly, noise };
    explicit GalleryProcessor (const Definition& definition = {}, Output output = Output::full)
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "plugkit_gallery", layout (definition, output))
    {
        setRateAndBufferSizeDetails (48000.0, 512);
    }

    juce::AudioProcessorValueTreeState& parameterState() { return state; }
    juce::RangedAudioParameter& parameter (const juce::String& id) { return *state.getParameter (id); }
    void set (const juce::String& id, float plain)
    {
        auto& p = parameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
    }
    // A monitor hold is neither a preset value nor an edit. Keep it outside the parameter tree.
    // Simulated host routing, never attached to the product's parameter tree.
    bool silentNoiseInput = false; // Set and read on the Gallery message thread only.
    enum class Send { offbeat, silent, disconnected };
    juce::AudioParameterChoice sidechain { juce::ParameterID { "gallery_send", 1 }, "Sidechain", { "Offbeat", "Silent", "No bus" }, 0 };
    Send send() const { return static_cast<Send> (sidechain.getIndex()); }

    juce::AudioParameterBool wetListen { juce::ParameterID { "wet_listen", 1 }, "Key Listen", false };

    plugkit::ui::DelayVisualizer::Bindings delayBindings()
    {
        using Display = plugkit::ui::DelayVisualizer;
        std::array<plugkit::ui::TapLane::TapParameters, plugkit::maxTaps> taps {};
        for (int i = 0; i < plugkit::maxTaps; ++i)
        {
            auto prefix = "tap_" + juce::String (i);
            taps[static_cast<size_t> (i)] = { &parameter (prefix + "_time"), &parameter (prefix + "_level"), &parameter (prefix + "_pan") };
        }
        const auto value = [this] (const char* id) {
            auto& param = parameter (id);
            return static_cast<double> (param.convertFrom0to1 (param.getValue()));
        };
        auto read = [value] {
            Display::Settings s;
            s.style = static_cast<Display::Style> (juce::roundToInt (value ("delay_style")));
            s.delayMode = static_cast<Display::DelayMode> (juce::roundToInt (value ("delay_mode")));
            s.sync = value ("delay_sync") > 0.5;
            s.freeze = value ("delay_freeze") > 0.5;
            s.taps = value ("delay_taps") > 0.5;
            s.gateOn = value ("gate_on") > 0.5;
            s.gateThresholdDb = value ("delay_gate_threshold");
            s.gateAuto = value ("delay_gate_auto") > 0.5;
            s.wow = value ("delay_wow") / 100;
            s.duck = value ("delay_duck") / 100;
            s.tempo = value ("delay_tempo");
            s.feedback = value ("feedback") / 100;
            s.width = value ("width") / 100;
            s.cross = value ("delay_cross") / 100;
            s.feelMs = value ("delay_feel");
            s.spreadMs = value ("delay_spread");
            s.startRight = value ("delay_start") > 0.5;
            s.lowCutHz = value ("lowcut");
            s.toneHz = value ("delay_tone");
            if (s.lowCutHz <= 20) s.lowCutHz = 0;
            if (s.toneHz >= 20000) s.toneHz = 0;
            s.noteLeft = plugkit::noteValueAt (juce::roundToInt (value ("echo_note")), Display::noteCount);
            s.noteRight = plugkit::noteValueAt (juce::roundToInt (value ("echo_right")), Display::noteCount);
            s.timeLeftMs = value ("echo_ms");
            s.timeRightMs = value ("echo_right_ms");
            return s;
        };
        // Delay1's loop-filter magnitude at the Gallery sample rate.
        const auto gain = [value] (double hz) {
            constexpr double rate = 48000.0;
            const double low = value ("lowcut"), high = value ("delay_tone");
            return plugkit::LoopStage::lowCutMagnitude (hz, low <= 20 ? 0 : low, plugkit::DcBlocker::defaultCorner, rate)
                   * plugkit::LoopStage::highCutMagnitude (hz, high >= 20000 ? 0 : high, value ("delay_resonance") / 100, rate);
        };
        return { parameter ("echo_note"), parameter ("echo_ms"), parameter ("feedback"), parameter ("width"),
                 parameter ("lowcut"), parameter ("delay_tone"), parameter ("tap_count"), taps, read, gain, state, delayHistory,
                 parameter ("delay_resonance"), state.getRawParameterValue ("bypass"),
                 nullptr, nullptr, &parameter ("echo_right"), &parameter ("echo_right_ms") };
    }

    // Every parameter back to its default: what a page starts from.
    void reset()
    {
        wetListen = false;
        for (auto* p : getParameters())
            p->setValueNotifyingHost (p->getDefaultValue());
    }

    // OutputLevelSource: a slow swell on each channel, the right a little behind the left.
    int outputLevelChannels() const override { return 2; }
    plugkit::OutputLevel readOutputLevel (int channel) override
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0 + channel * 0.7;
        const double rms = -14.0 + 6.0 * std::sin (t * 1.3) + 2.0 * std::sin (t * 4.1);
        return { rms + 5.0 + 1.5 * std::sin (t * 9.0), rms };
    }
    bool isClipLit (int) const override { return false; }
    void clearClipLights() override {}

    const juce::String getName() const override { return "plugkit Gallery"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    template <typename Layout>
    static void addBands (Layout& l, int lastSlot, bool dynamic)
    {
        namespace eq = plugkit::ui::eq;
        const juce::NormalisableRange<float> frequency (10.0f, 30000.0f, 0.0f, 0.2f);
        for (int slot = 2; slot <= lastSlot; ++slot)
        {
            const auto id = [slot] (const char* name) { return juce::ParameterID { "band" + juce::String (slot) + "_" + name, 1 }; };
            const auto name = "Band " + juce::String (slot);
            if (dynamic)
            {
                const auto scalar = [&] (const char* field, const char* title, float low, float high, float initial) {
                    return std::make_unique<juce::AudioParameterFloat> (id (field), name + " " + title, low, high, initial);
                };
                l.add (scalar ("attack", "Attack", 0, 100, 35), scalar ("release", "Release", 0, 100, 65),
                       scalar ("threshold", "Threshold", -60, 0, -24),
                       std::make_unique<juce::AudioParameterBool> (id ("threshold_auto"), name + " Auto", false),
                       std::make_unique<juce::AudioParameterBool> (id ("detection_source"), name + " Sidechain", false),
                       std::make_unique<juce::AudioParameterBool> (id ("detection_range"), name + " Detection Range", slot == 3),
                       std::make_unique<juce::AudioParameterFloat> (id ("detection_low"), name + " Low", frequency, 100.0f),
                       std::make_unique<juce::AudioParameterFloat> (id ("detection_high"), name + " High", frequency, 2000.0f),
                       std::make_unique<juce::AudioParameterFloat> (id ("dynamic_range"), name + " Dynamic Range",
                           juce::NormalisableRange<float> (-30.0f, 30.0f), 0.0f,
                           juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                               [] (float db, int) { return juce::String (db, 2) + " dB"; })),
                       std::make_unique<juce::AudioParameterBool> (id ("dynamics_bypass"), name + " Dynamics Bypass", false));
            }
            l.add (std::make_unique<juce::AudioParameterBool> (id ("in_use"), name + " In Use", slot == 3 || slot == 5),
                   std::make_unique<juce::AudioParameterBool> (id ("bypass"), name + " Bypass", false),
                   std::make_unique<juce::AudioParameterChoice> (id ("shape"), name + " Shape", eq::shapeNames(), 0),
                   std::make_unique<juce::AudioParameterFloat> (id ("frequency"), name + " Frequency", frequency, slot == 3 ? 400.0f : 3000.0f),
                   std::make_unique<juce::AudioParameterFloat> (id ("gain"), name + " Gain", juce::NormalisableRange<float> (-30.0f, 30.0f),
                                                                slot == 3 ? 4.0f : -5.0f),
                   std::make_unique<juce::AudioParameterFloat> (id ("q"), name + " Q", juce::NormalisableRange<float> (0.025f, 40.0f, 0.0f, 0.3f), 1.2f),
                   std::make_unique<juce::AudioParameterFloat> (id ("slope"), name + " Slope", juce::NormalisableRange<float> (6.0f, 96.0f), 12.0f),
                   std::make_unique<juce::AudioParameterBool> (id ("brickwall"), name + " Brickwall", false),
                   std::make_unique<juce::AudioParameterChoice> (id ("placement"), name + " Placement", eq::placementNames(), 0));
        }
    }

private:
    static juce::AudioParameterFloatAttributes text (int decimals, const juce::String& unit)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([decimals, unit] (float value, int) { return juce::String (value, decimals) + " " + unit; })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
    }

    static juce::NormalisableRange<float> skewed (float low, float high, float centre)
    {
        juce::NormalisableRange<float> range { low, high };
        range.setSkewForCentre (centre);
        return range;
    }

    static std::unique_ptr<juce::AudioParameterFloat> number (const char* id, const char* name, juce::NormalisableRange<float> range,
                                                              float initial, int decimals, const char* unit)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, initial, text (decimals, unit));
    }

    // Resolve definitions before APVTS or a control attachment caches a range.
    // Standalone pages and controls without a live binding keep their examples.
    struct LayoutBuilder
    {
        const Definition& definition;
        juce::AudioProcessorValueTreeState::ParameterLayout parameters;
        template <typename... T>
        void add (std::unique_ptr<T>... items)
        {
            (parameters.add (definition ? definition (std::move (items)) : Param (std::move (items))), ...);
        }
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout layout (const Definition& definition, Output output)
    {
        LayoutBuilder l { definition, {} };
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gate_mode", 1 }, "Gate mode",
                                                            juce::StringArray { "Gate", "Duck" }, 0));
        addBands (l, 5, false);
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "comp_character", 1 }, "Compressor character",
                                                            juce::StringArray { "Clean", "VCA", "FET", "Opto" }, 0),
               number ("wheel_amount", "Amount", { 0.0f, 100.0f, 1.0f }, 50.0f, 0, "%"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "wheel_power", 1 }, "Denoise", true),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "comp_colour_enabled", 1 }, "Colour enabled", true),
               number ("comp_threshold", "Threshold", { -60, 0 }, -18, 1, "dB"),
               number ("comp_colour", "Colour", { 0, 100 }, 0, 0, "%"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "comp_placement", 1 }, "Stereo Placement",
                                                            juce::StringArray { "Stereo", "Mid", "Side", "Dual Mono" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "comp_key", 1 }, "Detection Source",
                                                            juce::StringArray { "Internal", "External" }, 0),
               number ("gate_threshold", "Gate Threshold", { -60, 0 }, -40, 1, "dB"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_on", 1 }, "Gate", false));
        for (const auto* id : { "delay_key", "reverb_key" })
            l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, "Key Source",
                                                                juce::StringArray { "Input", "Sidechain" }, 0));
        for (juce::String prefix : { "delay_", "reverb_" })
            l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { prefix + "hold_sync", 1 }, "Gate Hold Sync", false),
                   std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { prefix + "hold_note", 1 }, "Gate Hold Note Value",
                                                                plugkit::ui::valueText::noteValueNames (18), 9));
        l.add (number ("delay_feel", "Feel", { -20, 20 }, 0, 1, "ms"),
               number ("delay_pitch", "Pitch", { -12, 12 }, 0, 1, "st"),
               number ("delay_resonance", "Resonance", { 0, 100 }, 0, 1, "%"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delay_change", 1 }, "Time Change",
                                                            juce::StringArray { "By Style", "Glide", "Jump" }, 0),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_mirror", 1 }, "Pitch Mirror", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_loop", 1 }, "Pitch In Loop", true));
        // Gate1 uses linear travel in 1 - 1/ratio. Keep infinity out of preset data.
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gate_strength", 1 }, "Gate Ratio",
                   juce::NormalisableRange<float> (1.0f / 3, 1), 1.0f, juce::AudioParameterFloatAttributes()
                       .withStringFromValueFunction ([] (float v, int) { return v >= 1 ? juce::String ("∞:1") : juce::String (1.0 / (1.0 - v), 2) + ":1"; })
                       .withValueFromStringFunction ([] (const juce::String& t) {
                           return t.contains ("∞") || t.startsWithIgnoreCase ("inf") ? 1.0f : 1.0f - 1.0f / std::max (1.5f, t.getFloatValue());
                       })),
               number ("gate_knee", "Gate Knee", { 0, 24 }, 0, 1, "dB"),
               number ("gate_ahead", "Gate Lookahead", { 0, 10 }, 2, 2, "ms"),
               number ("gate_hp", "Key Low Cut", skewed (20, 4000, 200), 100, 0, "Hz"),
               number ("gate_lp", "Key High Cut", skewed (250, 20000, 4000), 10000, 0, "Hz"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gate_slope", 1 }, "Key Filter Slope",
                                                            juce::StringArray { "12", "24", "48" }, 0),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_hp_on", 1 }, "Low Cut On", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_lp_on", 1 }, "High Cut On", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_ahead_on", 1 }, "Lookahead On", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "gate_listen", 1 }, "Key Listen", false));
        l.add (number ("delay_drive", "Drive", { 0, 24 }, 0, 1, "dB"),
               number ("delay_wow", "Wow", { 0, 100 }, 0, 0, "%"),
               number ("delay_diffuse", "Diffuse", { 0, 100 }, 0, 0, "%"),
               number ("delay_release", "Gate Release", skewed (10, 1000, 150), 150, 0, "ms"));
        l.add (number ("delay_tone", "Tone", skewed (1000, 20000, 6000), 20000, 0, "Hz"),
               number ("delay_hold", "Gate Hold", skewed (10, 1000, 150), 10, 0, "ms"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_gate_auto", 1 }, "Auto Gate", false),
               number ("delay_gate_threshold", "Gate Threshold", { -60, 0 }, -45, 1, "dB"),
               number ("delay_spread", "Spread", { 0, 25 }, 0, 1, "ms"),
               number ("delay_cross", "Cross", { 0, 100 }, 100, 0, "%"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delay_start", 1 }, "Start Side",
                                                            juce::StringArray { "Left", "Right" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delay_channel", 1 }, "Time Channel",
                                                            juce::StringArray { "Left", "Right" }, 0));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delay_mode", 1 }, "Delay mode",
                                                            juce::StringArray { "Single", "Dual", "Ping-pong" }, 2),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delay_style", 1 }, "Style",
                                                            juce::StringArray { "Clean", "Tape", "Analog", "Lo-Fi" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "echo_right", 1 }, "Time right",
                                                            plugkit::ui::DelayVisualizer::notes(), 10),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_sync", 1 }, "Sync", true),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_freeze", 1 }, "Freeze", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delay_taps", 1 }, "Taps", false),
               number ("delay_duck", "Duck", { 0, 100 }, 0, 0, "%"),
               number ("delay_tempo", "Tempo", { 30, 300, 1 }, 120, 0, "BPM"),
               number ("echo_ms", "Time", skewed (1, 4000, 375), 375, 1, "ms"),
               number ("echo_right_ms", "Time right", skewed (1, 4000, 375), 500, 1, "ms"),
               std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "tap_count", 1 }, "Tap Count", 0, plugkit::maxTaps, 3));
        for (int i = 0; i < plugkit::maxTaps; ++i)
        {
            const auto prefix = "tap_" + juce::String (i);
            auto tap = [&] (const char* suffix, const char* name, float lo, float initial) {
                l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { prefix + suffix, 1 }, name, lo, 1.0f, initial));
            };
            tap ("_time", "Tap time", 0, static_cast<float> (i + 1) / (i < 3 ? 4.0f : 9.0f));
            tap ("_level", "Tap level", 0, 0.6f);
            tap ("_pan", "Tap pan", -1, 0);
        }
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "echo_note", 1 }, "Echo note",
                                                            plugkit::ui::DelayVisualizer::notes(), 9));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "eq_layer", 1 }, "Layer",
                                                            juce::StringArray { "Tone & EQ", "Decay EQ" }, 0),
               number ("low_decay_hz", "Low Decay Frequency", skewed (50, 1000, 250), 250, 0, "Hz"),
               number ("high_decay_hz", "High Decay Frequency", skewed (1000, 16000, 4000), 4000, 0, "Hz"));
        l.add (number ("gain_scale", "Gain Scale", { 0, 200, 1 }, 100, 0, "%"));
        l.add (number ("reduction_scale", "Reduction scale", { 0, 24 }, 0, 1, "dB"),
               std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ratio", 1 }, "Ratio",
                   plugkit::ui::parameterTable::compressorRatioRange(), 4.0f, plugkit::ui::parameterTable::compressorRatioText()),
               number ("knee", "Knee", { 0, 72 }, 6, 1, "dB"),
               number ("comp_attack", "Attack", plugkit::ui::parameterTable::logarithmic (0.005, 250), 10, 3, "ms"),
               number ("comp_hold", "Hold", plugkit::ui::parameterTable::skewed (0, 500, 50), 0, 1, "ms"),
               number ("comp_release", "Release", plugkit::ui::parameterTable::logarithmic (5, 5000), 100, 1, "ms"));
        l.add (number ("input_gain", "Input Gain", { plugkit::inputGainLowDb, plugkit::inputGainHighDb }, 0, 1, "dB"),
               number ("input_pan", "Input Pan", { plugkit::inputPanLowPercent, plugkit::inputPanHighPercent }, 0, 0, "%"));
        l.add (number ("reverb_width", "Width", { 0, 150 }, 100, 1, "%"),
               number ("reverb_lowcut", "Low Cut", plugkit::ui::parameterTable::logarithmic (20, 1000), 80, 0, "Hz"),
               number ("reverb_tone", "Brightness", plugkit::ui::parameterTable::logarithmic (1000, 20000), 7000, 0, "Hz"),
               std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reverb_space", 1 }, "Space",
                   juce::NormalisableRange<float> { 0, 3 }, 2.0f,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) {
                       return plugkit::ui::reverbSpaceText (value, reverbSpaceNames());
                   })),
               number ("reverb_shimmer", "Shimmer", { 0, 100 }, 25, 0, "%"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "shimmer_pitch", 1 }, "Shimmer Pitch",
                                                            juce::StringArray { "-12", "+7", "+12", "+19", "+24" }, 2),
               number ("reverb_duck", "Duck", { 0, 100 }, 0, 0, "%"),
               number ("reverb_threshold", "Gate Threshold", { -60, 0 }, -40, 1, "dB"),
               number ("reverb_release", "Gate Release", skewed (10, 1000, 120), 60, 0, "ms"),
               number ("reverb_hold", "Gate Hold", skewed (10, 1000, 150), 250, 0, "ms"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "reverb_gate_auto", 1 }, "Auto Gate", true),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "reverb_gate", 1 }, "Gate", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "reverb_gate_bypass", 1 }, "Duck and Gate Bypass", false));
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "reverb_sync", 1 }, "Pre-delay Sync", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "reverb_freeze", 1 }, "Freeze Tail", false),
               number ("pre_delay_ms", "Pre-delay", { 0, 500 }, 115, 0, "ms"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gate_source", 1 }, "Gate Source",
                                                            juce::StringArray { "Drums", "Vocals", "Guitar", "Bass" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gate_key", 1 }, "Detection Source",
                                                            juce::StringArray { "Internal", "External" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "pre_delay_note", 1 }, "Pre-delay Note",
                                                            plugkit::ui::valueText::noteValueNames (18), 9),
               number ("character", "Character", { 0, 100 }, 45, 0, "%"),
               number ("distance", "Distance", { 0, 100 }, 60, 0, "%"),
               number ("low_decay", "Low Decay", { 0.5f, 2.0f }, 1.25f, 2, "x"),
               number ("high_decay", "High Decay", { 0.2f, 1.0f }, 0.85f, 2, "x"));
        l.add (number ("lookahead", "Lookahead", { 0, 5 }, 1, 2, "ms"),
               number ("limiter_attack", "Attack", plugkit::ui::parameterTable::squareRoot (0, 10), 2, 2, "ms"),
               number ("limiter_release", "Release", plugkit::ui::parameterTable::logarithmic (1, 1000), 200, 1, "ms"),
               number ("transient_link", "Transient Link", { 0, 100 }, 100, 1, "%"),
               number ("release_link", "Release Link", { 0, 100 }, 100, 1, "%"),
               number ("inflate_effect", "Inflate Effect", { 0, 100 }, 0, 1, "%"),
               number ("inflate_curve", "Inflate Curve", { -50, 50 }, 0, 1, ""),
               number ("clip", "Clip", { 0, 6 }, 0, 1, "dB"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto_release", 1 }, "Auto Release", true),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "limiter_style", 1 }, "Style",
                   juce::StringArray { "Transparent", "Punchy", "Dynamic", "Loud", "Safe" }, 0));
        // The fixed detector is independent of the editable bands in the EQ and reverb studies.
        const auto detectorHz = plugkit::ui::parameterTable::logarithmic (10, 30000);
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "comp_hp_on", 1 }, "Detection High-Pass", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "comp_band_on", 1 }, "Detection Free Band", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "comp_lp_on", 1 }, "Detection Low-Pass", false),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "comp_band_shape", 1 }, "Detection Free Band Shape",
                                                           juce::StringArray { "Bell", "Low Shelf", "High Shelf" }, 0),
               number ("comp_hp_frequency", "Detection High-Pass Frequency", detectorHz, 20, 1, "Hz"),
               number ("comp_lp_frequency", "Detection Low-Pass Frequency", detectorHz, 20000, 1, "Hz"),
               number ("comp_band_frequency", "Detection Free Band Frequency", detectorHz, 1000, 1, "Hz"),
               number ("comp_band_gain", "Detection Free Band Gain", { -30, 30 }, 0, 2, "dB"),
               number ("comp_band_q", "Detection Free Band Q", plugkit::ui::parameterTable::logarithmic (0.025, 40), 1, 3, ""));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "limiter_target", 1 }, "Target",
                   juce::StringArray { "Streaming", "Apple Music", "Podcast", "Broadcast", "Loud master", "Off" }, 0),
               number ("limiter_gain", "Gain", { 0.0f, 24.0f }, 0.0f, 1, "dB"),
               number ("ceiling", "Ceiling", { -12.0f, 0.0f }, -1.0f, 2, "dB"),
               number ("comp_hp_slope", "High-Pass Slope", { 6, 96, 6 }, 12, 0, "dB/oct"),
               number ("comp_lp_slope", "Low-Pass Slope", { 6, 96, 6 }, 12, 0, "dB/oct"),
               number ("detect_low", "Detection Low", skewed (10, 30000, 1000), 120, 0, "Hz"),
               number ("detect_high", "Detection High", skewed (10, 30000, 1000), 6000, 0, "Hz"),
               number ("gain", "Gain", { -30.0f, 30.0f }, 4.5f, 1, "dB"),
               number ("frequency", "Frequency", skewed (20.0f, 20000.0f, 1000.0f), 2400.0f, 0, "Hz"),
               number ("threshold", "Threshold", { -80.0f, 0.0f }, -40.0f, 1, "dB"),
               number ("gate_character", "Gate Character", { 0, 1 }, 0.5f, 2, ""),
               number ("hysteresis", "Hysteresis", { 0.0f, 12.0f }, 6.0f, 1, "dB"),
               number ("range", "Range", { 0.0f, 90.0f }, 40.0f, 1, "dB"),
               number ("mix", "Mix", { 0.0f, 100.0f }, 100.0f, 0, "%"),
               number ("width", "Width", { 0.0f, 100.0f }, 70.0f, 0, "%"),
               number ("size", "Size", { 50.0f, 200.0f }, 100.0f, 0, "%"),
               number ("decay", "Decay", skewed (0.2f, 20.0f, 2.0f), 2.4f, 2, "s"),
               number ("predelay", "Pre-delay", skewed (0.0f, 500.0f, 60.0f), 20.0f, 0, "ms"),
               number ("feedback", "Feedback", { 0.0f, 200.0f }, 45.0f, 0, "%"),
               number ("tone", "Tone", skewed (200.0f, 20000.0f, 3000.0f), 6000.0f, 0, "Hz"),
               number ("lowcut", "Low Cut", skewed (20.0f, 2000.0f, 200.0f), 120.0f, 0, "Hz"),
               number ("drive", "Drive", { 0.0f, 100.0f }, 35.0f, 0, "%"),
               number ("pitch", "Pitch", { -12.0f, 12.0f }, 0.0f, 1, "st"),
               number ("attack", "Attack", skewed (0.01f, 100.0f, 10.0f), 0.05f, 2, "ms"),
               number ("hold", "Hold", skewed (0.0f, 2000.0f, 50.0f), 40.0f, 0, "ms"),
               number ("release", "Release", skewed (5.0f, 4000.0f, 150.0f), 150.0f, 0, "ms"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "space", 1 }, "Space",
                                                            juce::StringArray { "Room", "Chamber", "Hall", "Plate" }, 2),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sync", 1 }, "Sync", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "invert_left", 1 }, "Invert Left", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "invert_right", 1 }, "Invert Right", true));
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "true_peak", 1 }, "True Peak", true),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "dc_filter", 1 }, "DC Filter", true),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "oversampling", 1 }, "Oversampling",
                                                            juce::StringArray { "Off", "2x", "4x", "8x" }, 2),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dither", 1 }, "Dither",
                                                            juce::StringArray { "Off", "16 bit", "24 bit" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "shaping", 1 }, "Noise Shaping",
                                                            juce::StringArray { "Flat", "Light", "Strong" }, 1));
        // Noise1 retains its original finite gain range and adds the other Output controls.
        if (output != Output::full)
        {
            l.add (number ("output_gain", "Output Gain", { -24, 24 }, 0, 2, "dB"));
            if (output == Output::noise)
            {
                plugkit::ui::OutputParameterIds ids;
                ids.outputGain = {};
                plugkit::ui::addOutputParameters (l.parameters, ids);
            }
        }
        else
            plugkit::ui::addOutputParameters (l.parameters);
        return std::move (l.parameters);
    }

    juce::AudioProcessorValueTreeState state;
    plugkit::ui::EditHistory delayHistory { *this };
};

} // namespace gallery
