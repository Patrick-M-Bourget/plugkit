#pragma once

#include "GalleryProcessor.h"
#include "plugkit/Gate.h"
#include "plugkit/ui/LevelGraph.h"
#include "plugkit/ui/ThresholdLine.h"

namespace gallery::preview
{
// Generate short mono bursts at 48 kHz in the same 16-sample runs as Gate1. No device or audio thread.
class GateFeed final : public plugkit::ui::LevelHistorySource<plugkit::ui::LevelGraph::Levels>
{
public:
    using Record = plugkit::ui::LevelGraph::Levels;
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
        gate.setSettings (settings, DetectionSource::Internal, {}, frame == 0);
        for (int i = 0; i < capacity; ++i, ++frame)
        {
            const double time = (frame % 18000) / 3000.0;
            const double input = -48.0 + 3.0 * std::sin (37.0 * time)
                                 + (35.0 + 7.0 * std::cos (9.0 * time)) * std::exp (-4.0 * std::fmod (time, 0.75));
            std::array<float, plugkit::runSamples> samples;
            samples.fill (static_cast<float> (plugkit::decibelsToGain (input)));
            float* channel = samples.data();
            double reduction = 0.0;
            gate.startRun();
            gate.process ({ &channel, 1, plugkit::runSamples }, nullptr,
                          [&reduction] (double gain) { reduction = std::max (reduction, -plugkit::gainToDecibels (gain)); });
            dest[i] = { input, input - reduction, reduction };
        }
        return capacity;
    }

private:
    GalleryProcessor& processor;
    plugkit::dynamics::GateStage gate;
    std::uint64_t frame = 0;
};
} // namespace gallery::preview
