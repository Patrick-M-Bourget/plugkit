#pragma once

// The gallery's stand-in for a plugin: host parameters with a plugin's names and ranges, for the controls on its pages
// to attach to, plugkit's Output section (addOutputParameters), and an Output Level that moves by itself, so the
// meters have something to show. It processes no audio; the gallery never runs it in a host.

#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/OutputParameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>

namespace gallery
{

class GalleryProcessor final : public juce::AudioProcessor, public plugkit::ui::OutputLevelSource
{
public:
    GalleryProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "plugkit_gallery", layout())
    {
    }

    juce::AudioProcessorValueTreeState& parameterState() { return state; }
    juce::RangedAudioParameter& parameter (const juce::String& id) { return *state.getParameter (id); }
    void set (const juce::String& id, float plain)
    {
        auto& p = parameter (id);
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
    }
    // Every parameter back to its default: what a page starts from.
    void reset()
    {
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

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (number ("reduction_scale", "Reduction scale", { 0, 24 }, 0, 1, "dB"),
               number ("ratio", "Ratio", { 1, 20 }, 4, 1, ":1"),
               number ("knee", "Knee", { 0, 24 }, 8, 1, "dB"));
        l.add (number ("pre_delay_ms", "Pre-delay", { 0, 500 }, 115, 0, "ms"),
               number ("character", "Character", { 0, 100 }, 45, 0, "%"),
               number ("distance", "Distance", { 0, 100 }, 60, 0, "%"),
               number ("low_decay", "Low Decay", { 0.25f, 2.0f }, 1.25f, 2, "x"),
               number ("high_decay", "High Decay", { 0.25f, 2.0f }, 0.85f, 2, "x"));
        l.add (number ("lookahead", "Lookahead", { 0, 5 }, 1, 2, "ms"),
               number ("limiter_attack", "Attack", { 0, 10 }, 2, 2, "ms"),
               number ("limiter_release", "Release", skewed (1, 1000, 100), 200, 1, "ms"),
               number ("transient_link", "Transient Link", { 0, 100 }, 60, 0, "%"),
               number ("release_link", "Release Link", { 0, 100 }, 85, 0, "%"),
               number ("inflate_effect", "Inflate Effect", { 0, 100 }, 15, 0, "%"),
               number ("inflate_curve", "Inflate Curve", { -50, 50 }, 12, 0, ""),
               number ("clip", "Clip", { 0, 6 }, 0, 1, "dB"),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto_release", 1 }, "Auto Release", true),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "limiter_style", 1 }, "Style",
                   juce::StringArray { "Transparent", "Punchy", "Dynamic", "Loud", "Safe" }, 0));
        l.add (number ("limiter_gain", "Gain", { 0.0f, 24.0f }, 4.0f, 1, "dB"),
               number ("ceiling", "Ceiling", { -12.0f, 0.0f }, -1.0f, 1, "dB"),
               number ("detect_low", "Detection Low", skewed (20, 20000, 1000), 120, 0, "Hz"),
               number ("detect_high", "Detection High", skewed (20, 20000, 1000), 6000, 0, "Hz"),
               number ("gain", "Gain", { -30.0f, 30.0f }, 4.5f, 1, "dB"),
               number ("frequency", "Frequency", skewed (20.0f, 20000.0f, 1000.0f), 2400.0f, 0, "Hz"),
               number ("threshold", "Threshold", { -80.0f, 0.0f }, -32.0f, 1, "dB"),
               number ("hysteresis", "Hysteresis", { 0.0f, 24.0f }, 6.0f, 1, "dB"),
               number ("range", "Range", { 0.0f, 40.0f }, 12.0f, 1, "dB"),
               number ("mix", "Mix", { 0.0f, 100.0f }, 60.0f, 0, "%"),
               number ("width", "Width", { 0.0f, 100.0f }, 70.0f, 0, "%"),
               number ("size", "Size", { 0.0f, 100.0f }, 60.0f, 0, "%"),
               number ("decay", "Decay", skewed (0.2f, 20.0f, 2.0f), 2.4f, 2, "s"),
               number ("predelay", "Pre-delay", skewed (0.0f, 500.0f, 60.0f), 20.0f, 0, "ms"),
               number ("feedback", "Feedback", { 0.0f, 100.0f }, 45.0f, 0, "%"),
               number ("tone", "Tone", skewed (200.0f, 20000.0f, 3000.0f), 6000.0f, 0, "Hz"),
               number ("lowcut", "Low Cut", skewed (20.0f, 2000.0f, 200.0f), 120.0f, 0, "Hz"),
               number ("drive", "Drive", { 0.0f, 100.0f }, 35.0f, 0, "%"),
               number ("pitch", "Pitch", { -12.0f, 12.0f }, 0.0f, 1, "st"),
               number ("attack", "Attack", skewed (0.1f, 100.0f, 10.0f), 5.0f, 1, "ms"),
               number ("hold", "Hold", skewed (0.0f, 500.0f, 50.0f), 40.0f, 0, "ms"),
               number ("release", "Release", skewed (5.0f, 2000.0f, 150.0f), 120.0f, 0, "ms"),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "space", 1 }, "Space",
                                                            juce::StringArray { "Room", "Chamber", "Hall", "Plate" }, 2),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sync", 1 }, "Sync", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "invert_left", 1 }, "Invert Left", false),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "invert_right", 1 }, "Invert Right", true));
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "true_peak", 1 }, "True Peak", true),
               std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "dc_filter", 1 }, "DC Filter", false),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "oversampling", 1 }, "Oversampling",
                                                            juce::StringArray { "No OS", "2x", "4x", "8x" }, 1),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dither", 1 }, "Dither",
                                                            juce::StringArray { "Off", "16 bit", "24 bit" }, 0),
               std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "shaping", 1 }, "Noise Shaping",
                                                            juce::StringArray { "Flat", "Light", "Strong" }, 1));
        plugkit::ui::addOutputParameters (l);
        return l;
    }

    juce::AudioProcessorValueTreeState state;
};

} // namespace gallery
