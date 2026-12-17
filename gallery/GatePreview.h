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
            processor.set ("hysteresis", static_cast<float> (settingsOf (source).hysteresisDb));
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
    explicit GateFeed (GalleryProcessor& p) : processor (p) { gate.prepare (48000, 1); }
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
        const auto& source = plugkit::gateSource::settingsOf (selected);
        const bool bypass = plain ("bypass") > 0.5f;
        const double trim = plain ("output_gain");
        settings.inverseRatio = 1.0 / source.ratio;
        settings.kneeDb = source.kneeDb;
        DetectionEq eq;
        eq.highPass.on = source.keyHighPassOn;
        eq.highPass.filter.frequency = source.keyHighPassHz;
        eq.lowPass.on = source.keyLowPassOn;
        eq.lowPass.filter.frequency = source.keyLowPassHz;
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
