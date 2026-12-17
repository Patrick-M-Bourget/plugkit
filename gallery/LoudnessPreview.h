#pragma once

#include "plugkit/ui/LoudnessSource.h"

namespace gallery::preview
{
struct LoudnessFeed final : plugkit::ui::LoudnessSource
{
    LoudnessFeed() { meter.prepare (48000, 2); }
    void push (const float* const* samples)
    {
        if (! paused) meter.process (samples, 2, 16);
    }
    plugkit::loudness::Reading readLoudness() override { return meter.reading(); }
    void restartLoudness() override { meter.resetIntegrated(); }
    double loudnessTargetLufs() const override { return -14; }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool hold) override { paused = hold; }
    bool loudnessPaused() const override { return paused; }

private:
    plugkit::loudness::Meter meter;
    bool paused = false;
};
}
