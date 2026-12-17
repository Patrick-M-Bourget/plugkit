#pragma once

#include "plugkit/ui/LoudnessSource.h"
#include <array>
#include <cmath>
#include <numbers>

namespace gallery::preview
{
// One output peak per 16 samples in PreviewHistory. Use each peak as the
// amplitude of a 1 kHz tone for a matching 48 kHz mono loudness measurement.
struct LoudnessFeed final : plugkit::ui::LoudnessSource
{
    LoudnessFeed()
    {
        meter.prepare (48000, 1);
        for (size_t i = 0; i < cycle.size(); ++i)
            cycle[i] = static_cast<float> (std::sin (std::numbers::pi * static_cast<double> (i) / 24));
    }
    void push (double db)
    {
        if (paused) return;
        const float amplitude = static_cast<float> (std::pow (10.0, db / 20));
        std::array<float, 16> block;
        for (auto& sample : block)
            sample = amplitude * cycle[phase++ % cycle.size()];
        const float* channel = block.data();
        meter.process (&channel, 1, 16);
    }
    plugkit::loudness::Reading readLoudness() override { return meter.reading(); }
    void restartLoudness() override { meter.resetIntegrated(); }
    double loudnessTargetLufs() const override { return -14; }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool hold) override { paused = hold; }
    bool loudnessPaused() const override { return paused; }

private:
    plugkit::loudness::Meter meter;
    std::array<float, 48> cycle {};
    size_t phase = 0;
    bool paused = false;
};
}
