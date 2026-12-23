#pragma once

#include "StereoOutput.h"
#include "plugkit/Crossfade.h"
#include "plugkit/DelayLine.h"
#include "plugkit/InputStage.h"
#include "plugkit/Gate.h"
#include "plugkit/GateSource.h"
#include "plugkit/ui/LevelGraph.h"
#include "plugkit/ui/ThresholdLine.h"

namespace gallery::preview
{
// Gate1 stores relative trims. The study exposes milliseconds to the existing
// inset and knobs, so keep each ratio when Character moves the base curve.
struct GateTiming
{
    explicit GateTiming (GalleryProcessor& owner) : processor (owner) {}
    void update (bool reset)
    {
        using namespace plugkit::gateSource;
        if (busy) return;
        const juce::ScopedValueSetter<bool> guard (busy, true);
        const auto source = static_cast<Source> (juce::roundToInt (read ("gate_source")));
        if (reset)
        {
            processor.set ("gate_character", 0.5f);
            processor.set ("gate_slope", 0);
            processor.set ("gate_ahead_on", 0);
            const auto& defaults = settingsOf (source);
            processor.set ("hysteresis", static_cast<float> (defaults.hysteresisDb));
            processor.set ("gate_strength", static_cast<float> (1.0 - 1.0 / defaults.ratio));
            processor.set ("gate_knee", static_cast<float> (defaults.kneeDb));
            processor.set ("gate_hp", static_cast<float> (defaults.keyHighPassHz));
            processor.set ("gate_lp", static_cast<float> (defaults.keyLowPassHz));
            processor.set ("gate_hp_on", defaults.keyHighPassOn ? 1 : 0);
            processor.set ("gate_lp_on", defaults.keyLowPassOn ? 1 : 0);
        }
        const auto base = timingAt (source, read ("gate_character"));
        const double next[] { base.attackMs, base.holdMs, base.releaseMs };
        constexpr const char* ids[] { "attack", "hold", "release" };
        for (size_t i = 0; i < last.size(); ++i)
        {
            auto& previous = last[i];
            const double actual = read (ids[i]);
            if (reset || previous.base <= 0)
                previous.trim = 1;
            else if (std::abs (actual - previous.shown) > 1.0e-5)
                previous.trim = std::clamp (actual / previous.base, 0.25, 4.0);
            previous.base = next[i];
            processor.set (ids[i], static_cast<float> (next[i] * previous.trim));
            previous.shown = read (ids[i]);
        }
    }
    double read (const char* id)
    {
        auto& p = processor.parameter (id);
        return p.convertFrom0to1 (p.getValue());
    }
    struct Part { double base = 0, trim = 1, shown = 0; };
    GalleryProcessor& processor;
    std::array<Part, 3> last {};
    bool busy = false;
};

// Generate short stereo bursts at 48 kHz in the same 16-sample runs as Gate1. No device or audio thread.
class GateFeed final : public plugkit::ui::LevelHistorySource<plugkit::ui::LevelGraph::Levels>
{
public:
    using Record = plugkit::ui::LevelGraph::Levels;
    StereoOutput output;
    explicit GateFeed (GalleryProcessor& p) : output (p), processor (p)
    {
        constexpr int budgetMs = 10;
        gate.prepare (48000, 2, plugkit::dynamics::GateSettings {}.levelHoldMs, budgetMs);
        dryShare.configure (plugkit::glideTimeConstantSeconds * 48000, 1.0e-6);
        inputStage.prepare (48000, 2);
        parallelDelay.prepare (2, budgetMs * 48);
        dryDelay.prepare (2, budgetMs * 48);
        keyDelay.prepare (2, budgetMs * 48);
    }
    void skipLevels() override {}
    int levelHistoryCapacity() const override { return frame == 0 ? 15000 : 50; }

    int readLevels (Record* dest, int capacity) override
    {
        using namespace plugkit::dynamics;
        auto plain = [this] (const char* id) { return processor.parameterState().getRawParameterValue (id)->load(); };
        GateSettings settings;
        settings.on = true;
        settings.mode = plain ("gate_mode") > 0.5f ? GateMode::Duck : GateMode::Gate;
        settings.thresholdDb = plain ("threshold");
        settings.rangeDb = plain ("range");
        settings.hysteresisDb = plain ("hysteresis");
        settings.attackMs = plain ("attack");
        settings.holdMs = plain ("hold");
        settings.releaseMs = plain ("release");
        using plugkit::gateSource::Source;
        const auto selected = static_cast<Source> (juce::roundToInt (plain ("gate_source")));
        const bool listen = plain ("gate_listen") > 0.5f;
        const bool bypass = plain ("bypass") > 0.5f;
        inputStage.setSettings ({ plain ("input_gain"), plain ("input_pan") / 100.0 }, frame == 0);
        const double dryAmount = 1 - plain ("mix") / 100.0;
        if (frame == 0) dryShare.reset (dryAmount);
        else dryShare.setTarget (dryAmount);
        output.begin (bypass, listen);
        settings.inverseRatio = 1.0 - plain ("gate_strength");
        settings.kneeDb = plain ("gate_knee");
        settings.lookaheadOn = plain ("gate_ahead_on") > 0.5f;
        settings.lookaheadMs = plain ("gate_ahead");
        DetectionEq eq;
        eq.highPass.on = plain ("gate_hp_on") > 0.5f;
        eq.highPass.filter.frequency = plain ("gate_hp");
        eq.lowPass.on = plain ("gate_lp_on") > 0.5f;
        eq.lowPass.filter.frequency = plain ("gate_lp");
        eq.highPass.filter.slope = eq.lowPass.filter.slope = 12.0 * std::exp2 (plain ("gate_slope"));
        const bool external = plain ("gate_key") > 0.5f;
        gate.setSettings (settings, external ? DetectionSource::External : DetectionSource::Internal, eq, frame == 0);
        for (int i = 0; i < capacity; ++i, ++frame)
        {
            const double time = (frame % 18000) / 3000.0;
            double input = -90.0;
            double pitch = 440.0;
            switch (selected)
            {
                case Source::drums:
                {
                    const double age = std::fmod (time, 0.5);
                    input = -57 + 54 * std::exp (-13 * age);
                    pitch = 135 + 490 * std::exp (-55 * age);
                    break;
                }
                case Source::vocals:
                {
                    // A sustained vowel, then a short tail below the default -46 dB closing level.
                    const double age = std::fmod (time, 0.75);
                    const double envelope = std::exp (-4.0 * age - 8.0 * std::max (0.0, age - 0.25));
                    input = -56.0 + 3.0 * std::sin (37.0 * time) + (43.0 + 7.0 * std::cos (9.0 * time)) * envelope;
                    pitch = 215 + 18 * std::sin (time * 14);
                    break;
                }
                case Source::guitar:
                    input = -54 + 46 * std::exp (-2.2 * std::fmod (time, 1.5));
                    pitch = 330;
                    break;
                case Source::bass:
                    input = -52 + 41 * std::exp (-5 * std::max (0.0, std::fmod (time, 1.0) - 0.46));
                    pitch = std::fmod (time, 2.0) < 1 ? 82.4 : 110;
                    break;
            }
            // A quieter, phase-offset right channel lets the shared detector
            // react to a stereo source and keeps the two meter lanes distinct.
            using Block = std::array<std::array<float, plugkit::runSamples>, 2>;
            Block dry, main, heard;
            std::array<float, plugkit::runSamples> sidechain;
            // An offbeat mono pulse makes the key distinct from the stereo input.
            const double pulse = processor.send() != GalleryProcessor::Send::offbeat ? 0.0 : 0.55 * std::exp (-23.0 * std::fmod (time + 0.25, 0.5));
            const double amplitude = plugkit::decibelsToGain (input);
            const double balance = 0.68 + 0.22 * std::sin (time * 3.0);
            float inputPeak = 0;
            for (size_t n = 0; n < plugkit::runSamples; ++n)
            {
                if (external)
                    sidechain[n] = static_cast<float> (pulse * std::sin (juce::MathConstants<double>::twoPi * 120.0 * (time + static_cast<double> (n) / 48000.0)));
                dry[0][n] = static_cast<float> (amplitude * std::sin (phase));
                dry[1][n] = static_cast<float> (amplitude * balance * std::sin (phase + 0.65));
                phase += juce::MathConstants<double>::twoPi * pitch / 48000.0;
                if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
            }
            Block delayed = dry, parallel {};
            float* channels[] { main[0].data(), main[1].data() };
            float* original[] { dry[0].data(), dry[1].data() };
            float* aligned[] { delayed[0].data(), delayed[1].data() };
            float* monitor[] { heard[0].data(), heard[1].data() };
            constexpr int count = plugkit::runSamples;
            float* processedDry[] { parallel[0].data(), parallel[1].data() };
            dryDelay.process ({ original, 2, count }, { aligned, 2, count }, gate.latencySamples());
            inputStage.process ({ original, 2, count });
            for (size_t n = 0; n < plugkit::runSamples; ++n)
                inputPeak = std::max ({ inputPeak, std::abs (dry[0][n]), std::abs (dry[1][n]) });
            parallelDelay.process ({ original, 2, count }, { processedDry, 2, count }, gate.latencySamples());
            main = dry;
            double reduction = 0;
            gate.startRun();
            const float* mono = sidechain.data();
            const plugkit::ConstAudioBlock keyInput { &mono, 1, count };
            gate.process ({ channels, 2, count }, external && processor.send() != GalleryProcessor::Send::disconnected ? &keyInput : nullptr,
                          [&reduction] (double gain) { reduction = std::max (reduction, -plugkit::gainToDecibels (gain)); });
            const auto& key = gate.detectionSignal();
            for (int ch = 0; ch < 2; ++ch)
                std::copy_n (key.channels[key.numChannels == 1 ? 0 : ch], count, monitor[ch]);
            keyDelay.process ({ monitor, 2, count }, { monitor, 2, count }, gate.latencySamples() - gate.detectionLeadSamples());
            plugkit::crossfade (dryShare, { channels, 2, count }, { processedDry, 2, count });
            if (bypass) main = delayed;
            else if (listen) main = heard;
            const auto db = output.process ({ original, 2, count }, { channels, 2, count });
            dest[i] = { juce::Decibels::gainToDecibels (inputPeak, -90.0f), db, bypass ? 0.0 : reduction };
        }
        return capacity;
    }

private:
    GalleryProcessor& processor;
    plugkit::dynamics::GateStage gate;
    plugkit::Smoother dryShare;
    plugkit::InputStage inputStage;
    plugkit::DelayLine dryDelay, parallelDelay, keyDelay;
    std::uint64_t frame = 0;
    double phase = 0;
};
} // namespace gallery::preview
