#pragma once

#include "GalleryProcessor.h"
#include "plugkit/InputStage.h"
#include "plugkit/OutputLevelTap.h"
#include "plugkit/BandResponse.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/eq/BandEditing.h"

namespace gallery::preview
{
// A plugin of 6 Bands for the live EQ display: Band 1 a fixed Low Cut on a "low_cut" of its own (reverb1's), Bands 2 to 6
// with signed Dynamic Range. The Gallery supplies simulated movement without running audio.
class EqBandsProcessor final : public juce::AudioProcessor
{
public:
    EqBandsProcessor() : state (*this, nullptr, "bands", layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        const juce::NormalisableRange<float> frequency (10.0f, 30000.0f, 0.0f, 0.2f);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "low_cut", 1 }, "Low Cut", frequency, 80.0f));
        GalleryProcessor::addBands (l, 6, true);
        return l;
    }

    const juce::String getName() const override { return "Bands"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

struct LiveEq final : plugkit::ui::eq::EqHost
{
    LiveEq()
    {
        parameters.setFixed (1, { .shape = plugkit::Shape::LowCut, .frequency = 80.0, .q = 0.7, .slope = 12.0 });
    }
    plugkit::ui::EditHistory& editHistory() override { return history; }
    double sampleRate() const override { return 48000.0; }

    // Every tone feeds both the spectrum and the detector. The detector
    // integrates tone powers, avoiding a second audio engine on the UI thread.
    static constexpr std::array<double, 4> hz { 180, 400, 3000, 110 };
    struct Envelope
    {
        double level = -80, amount = 0, mean = -24, variance = 0, age = 0, sustain = 0;
        void advance (double db, double threshold, bool automatic, double attack, double release, double seconds)
        {
            level = db;
            const auto step = [seconds] (double tau) { return -std::expm1 (-seconds / tau); };
            if (db > -80)
            {
                if (age <= 0) mean = db;
                const double delta = db - mean;
                const double rate = step (delta > 0 ? 4.5 : 1.25);
                mean += rate * delta;
                variance += rate * (delta * delta - variance);
                age += seconds;
            }
            // EQ1 Dynamics.cpp's 3 dB knee, 12 dB overshoot and timing scales.
            const double over = db - (automatic ? mean + 0.2 * std::sqrt (variance) : threshold);
            const double t = std::clamp ((over + 3) / 18, 0.0, 1.0);
            const double target = automatic && age < 0.25 ? 0 : t * t * (3 - 2 * t);
            sustain += step (0.5) * (target - sustain);
            const bool rising = target > amount;
            const double tau = rising ? 0.06 / (3 + std::max (0.0, over)) : 0.04 + 0.46 * sustain;
            amount += step (tau * std::pow (10.0, ((rising ? attack : release) - 50) / 50)) * (target - amount);
        }
    };
    std::array<Envelope, 7> envelopes {};
    double drive = -18;
    double inputPower = 1, mix = 1;

    // The study models each band's magnitude at the synthetic tones. Keep the
    // graph's full response independent of the parallel blend, like the editor.
    double blendedGain (double frequency) const
    {
        return 1 + mix * (plugkit::decibelsToGain (responseDb (frequency)) - 1);
    }

    double toneDb (size_t i) const
    {
        constexpr std::array<double, 4> relative { -3, 0, -5, 0 };
        return drive + relative[i];
    }
    void advance (double seconds)
    {
        for (int slot = 1; slot <= editing.slots(); ++slot)
        {
            auto& env = envelopes.at (static_cast<size_t> (slot));
            const auto band = editing.band (slot);
            if (! band.eq.inUse || band.eq.bypass || ! isDynamic (band) || band.dynamicsBypass)
            {
                env = {};
                continue;
            }
            auto read = [&] (const char* field) { return parameters.value (slot, field, 0); };
            const bool external = read ("detection_source") > 0.5;
            const bool free = read ("detection_range") > 0.5;
            const double low = std::max (1.0, read ("detection_low")), high = std::max (low, read ("detection_high"));
            double power = 0;
            for (size_t i = 0; i < hz.size(); ++i)
            {
                if ((i == 3) != external) continue;
                const double ratio = hz[i] / std::max (1.0, band.eq.frequency);
                const double loss = free ? 24 * std::max (0.0, std::log2 (std::max (low / hz[i], hz[i] / high)))
                                         : 10 * std::log10 (1 + std::pow (band.eq.q * (ratio - 1 / ratio), 2));
                power += std::pow (10.0, (toneDb (i) - loss) / 10);
            }
            if (! external) power *= inputPower;
            env.advance (10 * std::log10 (std::max (1.0e-8, power)), read ("threshold"), read ("threshold_auto") > 0.5,
                         read ("attack"), read ("release"), seconds);
        }
    }

    int rangeDb = 12;
    const std::atomic<float>* bypass = nullptr;
    const std::atomic<float>* globalBypass() const override { return bypass; }
    int displayRangeDb() const override { return rangeDb; }
    bool bypassed() const { return bypass != nullptr && bypass->load() > 0.5f; }
    const plugkit::ui::AnalyzerSettings* analyzer = nullptr;
    std::array<unsigned, 3> samples {};
    plugkit::ui::AnalyzerSettings analyzerSettings() const override { return analyzer != nullptr ? *analyzer : EqHost::analyzerSettings(); }
    int analysisCapacity() const override { return analyzer != nullptr ? 800 : 0; }
    double responseDb (double frequency) const
    {
        if (bypassed()) return 0;
        double response = 0;
        for (int slot = 1; slot <= editing.slots(); ++slot)
        {
            auto filter = editing.band (slot).eq;
            if (! filter.inUse || filter.bypass) continue;
            filter.gain = liveGainDb (slot);
            response += plugkit::bandResponseDb (filter, frequency, sampleRate());
        }
        return response;
    }
    int readAnalysis (plugkit::ui::eq::Tap tap, float* data, int count) override
    {
        using Tap = plugkit::ui::eq::Tap;
        auto& sample = samples[static_cast<size_t> (tap)];
        std::array<double, 4> amplitudes {};
        for (size_t i = 0; i < hz.size(); ++i)
            if ((tap == Tap::sidechain) == (i == 3))
            {
                amplitudes[i] = plugkit::decibelsToGain (toneDb (i));
                if (tap != Tap::sidechain) amplitudes[i] *= std::sqrt (inputPower);
                if (tap == Tap::postEq) amplitudes[i] *= blendedGain (hz[i]);
            }
        for (int i = 0; i < count; ++i)
        {
            const double t = juce::MathConstants<double>::twoPi * (sample++ % 48000) / sampleRate();
            double value = 0;
            for (size_t n = 0; n < hz.size(); ++n)
                value += amplitudes[n] * std::sin (hz[n] * t);
            data[i] = static_cast<float> (value);
        }
        return count;
    }
    bool hasProcessedAudio() const override { return true; }
    double liveGainDb (int slot) const override
    {
        if (slot < 1 || slot > editing.slots()) return 0;
        const auto band = editing.band (slot);
        if (bypassed() || band.eq.bypass) return 0;
        const double amount = envelopes.at (static_cast<size_t> (slot)).amount;
        const double delta = band.dynamicsBypass || ! isDynamic (band) ? 0 : amount * band.dynamicRange;
        return juce::jlimit (-30.0, 30.0, (band.eq.gain + delta) * parameters.gainScale());
    }

    EqBandsProcessor processor;
    plugkit::ui::EditHistory history { processor };
    // New bands and Clear Dynamics use EQ1 defaults. The initial examples are seeded in GalleryProcessor.
    plugkit::ui::eq::BandParameters parameters { processor.state, 6, [] (int slot, const juce::String& name) -> juce::String {
                                                    if (slot == 1)
                                                        return name == plugkit::ui::eq::field::frequency ? "low_cut" : "";
                                                    return "band" + juce::String (slot) + "_" + name;
                                                }, { { "threshold", -30 }, { "threshold_auto", 1 }, { "attack", 50 }, { "release", 50 },
                                                     { "detection_source", 0 }, { "detection_range", 0 },
                                                     { "detection_low", 20 }, { "detection_high", 20000 } } };
    int auditionSlot = 0;
    plugkit::ui::eq::BandEditing editing { parameters, history };
};

// Generate the analyzer's three main tones on a separate clock. The output
// must keep metering when the user turns the analyzer off or changes taps.
struct EqOutput final : plugkit::ui::OutputLevelSource, private juce::Timer
{
    EqOutput (LiveEq& source, GalleryProcessor& processor)
        : live (source), state (processor.parameterState()), parameters (state)
    {
        input.prepare (live.sampleRate(), 2);
        stage.prepare (live.sampleRate(), 2);
        for (auto& tap : taps) tap.prepare (live.sampleRate());
    }

    // Both Analyzer examples follow the active processor, including state
    // restored from the production footer, on the existing preview clock.
    std::vector<std::function<void()>> refreshAnalyzer;

    void startPreview()
    {
        timerCallback();
        startTimerHz (30);
    }

    void advance()
    {
        constexpr int count = 1600; // 48 kHz at the Gallery's 30 Hz tick
        std::array<float, count> left {}, right {};
        double dryPower = 0, wetPower = 0;
        for (size_t i = 0; i < 3; ++i)
        {
            const auto hz = LiveEq::hz[i];
            const double dry = plugkit::decibelsToGain (live.toneDb (i));
            const double wet = dry * plugkit::decibelsToGain (live.responseDb (hz));
            const double blended = dry + live.mix * (wet - dry);
            dryPower += dry * dry;
            wetPower += wet * wet;
            const auto step = juce::MathConstants<double>::twoPi * hz / live.sampleRate();
            for (int n = 0; n < count; ++n)
            {
                const double phase = step * (sample + n);
                left[static_cast<size_t> (n)] += static_cast<float> (blended * std::sin (phase));
                right[static_cast<size_t> (n)] += static_cast<float> (blended * std::sin (phase + 0.5 * static_cast<double> (i)));
            }
        }
        sample = (sample + count) % 48000;
        // Estimate compensation from the power of the synthetic input.
        compensation = ! live.bypassed() && parameters.autoGain() && wetPower > 0
                     ? live.mix * 10 * std::log10 (dryPower / wetPower) : 0;
        stage.setSettings (live.bypassed() ? plugkit::OutputSettings {} : parameters.read(), compensation, true);
        float* channels[] { left.data(), right.data() };
        // A per-channel input trim commutes with this study's linear tone gains.
        input.process ({ channels, 2, count });
        stage.process ({ channels, 2, count });
        for (size_t ch = 0; ch < taps.size(); ++ch)
        {
            taps[ch].process (channels[ch], count);
            for (float v : ch == 0 ? left : right)
                if (std::abs (v) > 1) { clips[ch] = true; break; }
        }
    }
    int outputLevelChannels() const override { return 2; }
    plugkit::OutputLevel readOutputLevel (int ch) override { return taps.at (static_cast<size_t> (ch)).read(); }
    bool isClipLit (int ch) const override { return clips.at (static_cast<size_t> (ch)); }
    void clearClipLights() override { clips.fill (false); }

    LiveEq& live;
    juce::AudioProcessorValueTreeState& state;
    plugkit::InputStage input;
    plugkit::ui::OutputParameterReader parameters;
    plugkit::OutputStage stage;
    std::array<plugkit::OutputLevelTap, 2> taps;
    std::array<bool, 2> clips {};
    double compensation = 0;
    int sample = 0;

private:
    void timerCallback() override
    {
        for (auto& refresh : refreshAnalyzer) refresh();
        const auto read = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
        live.mix = read ("mix") / 100.0;
        input.setSettings (live.bypassed() ? plugkit::InputSettings {}
                                          : plugkit::InputSettings { read ("input_gain"), read ("input_pan") / 100.0 }, true);
        // Measure the actual InputStage balance for the synthetic mono analyzer
        // and internal detector. The separate sidechain keeps its source level.
        float l = 1, r = 1;
        float* probe[] { &l, &r };
        input.process ({ probe, 2, 1 });
        live.inputPower = 0.5 * (l * l + r * r);
        live.drive = -21.0 + 16.0 * std::sin (inputPhase);
        inputPhase += 0.06;
        live.advance (1.0 / 30);
        advance();
    }
    double inputPhase = 0.0;
};
}
