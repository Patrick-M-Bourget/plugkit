#pragma once

#include "GalleryProcessor.h"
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
            processor.set ("character", 50);
            const auto& defaults = settingsOf (source);
            processor.set ("hysteresis", static_cast<float> (defaults.hysteresisDb));
            processor.set ("gate_strength", static_cast<float> (1.0 - 1.0 / defaults.ratio));
            processor.set ("gate_knee", static_cast<float> (defaults.kneeDb));
            processor.set ("gate_hp", static_cast<float> (defaults.keyHighPassHz));
            processor.set ("gate_lp", static_cast<float> (defaults.keyLowPassHz));
            processor.set ("gate_hp_on", defaults.keyHighPassOn ? 1 : 0);
            processor.set ("gate_lp_on", defaults.keyLowPassOn ? 1 : 0);
        }
        const auto base = timingAt (source, read ("character") / 100.0);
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

// Generate short mono bursts at 48 kHz in the same 16-sample runs as Gate1. No device or audio thread.
class GateFeed final : public plugkit::ui::LevelHistorySource<plugkit::ui::LevelGraph::Levels>
{
public:
    using Record = plugkit::ui::LevelGraph::Levels;
    std::function<void (double)> onPeak;
    explicit GateFeed (GalleryProcessor& p) : processor (p) { gate.prepare (48000, 1, plugkit::dynamics::GateSettings {}.levelHoldMs, 10); }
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
        const double trim = plain ("output_gain");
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
        gate.setSettings (settings, DetectionSource::Internal, eq, frame == 0);
        for (int i = 0; i < capacity; ++i, ++frame)
        {
            const double time = (frame % 18000) / 3000.0;
            double input = -48.0 + 3.0 * std::sin (37.0 * time)
                                 + (35.0 + 7.0 * std::cos (9.0 * time)) * std::exp (-4.0 * std::fmod (time, 0.75));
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
                    pitch = 215 + 18 * std::sin (time * 14);
                    break;
                case Source::guitar:
                    input = -54 + 46 * std::exp (-2.2 * std::fmod (time, 1.5));
                    pitch = 330;
                    break;
                case Source::bass:
                    input = -52 + 41 * std::exp (-5 * std::max (0.0, std::fmod (time, 1.0) - 0.46));
                    pitch = std::fmod (time, 2.0) < 1 ? 82.4 : 110;
                    break;
            }
            std::array<float, plugkit::runSamples> samples;
            // A pitched burst keeps the detector meaningful when a source enables a high-pass filter.
            const auto amplitude = static_cast<float> (plugkit::decibelsToGain (input));
            for (auto& sample : samples)
            {
                sample = amplitude * static_cast<float> (std::sin (phase));
                phase += juce::MathConstants<double>::twoPi * pitch / 48000.0;
                if (phase >= juce::MathConstants<double>::twoPi) phase -= juce::MathConstants<double>::twoPi;
            }
            float* channel = samples.data();
            double reduction = 0.0;
            gate.startRun();
            gate.process ({ &channel, 1, plugkit::runSamples }, nullptr,
                          [&reduction] (double gain) { reduction = std::max (reduction, -plugkit::gainToDecibels (gain)); });
            dest[i] = { input, bypass ? input : input + trim - reduction, bypass ? 0.0 : reduction };
            if (listen && ! bypass)
            {
                const auto& key = gate.detectionSignal();
                float peak = 0;
                if (key.numChannels > 0)
                    for (int n = 0; n < key.numSamples; ++n)
                        peak = std::max (peak, std::abs (key.channels[0][n]));
                dest[i].outputDb = juce::Decibels::gainToDecibels (peak, -90.0f);
            }
            if (onPeak) onPeak (dest[i].outputDb);
        }
        return capacity;
    }

private:
    GalleryProcessor& processor;
    plugkit::dynamics::GateStage gate;
    std::uint64_t frame = 0;
    double phase = 0;
};
} // namespace gallery::preview
