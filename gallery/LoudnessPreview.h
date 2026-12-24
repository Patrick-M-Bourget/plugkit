#pragma once

#include "plugkit/ui/LoudnessSource.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/controls/ChoiceChip.h"
#include "plugkit/ui/staple/controls/PillButton.h"
#include "plugkit/ui/staple/Help.h"
#include "GalleryProcessor.h"
#include "plugkit/ui/LoudnessTargetText.h"

namespace gallery::preview
{
struct LoudnessFeed final : plugkit::ui::LoudnessSource
{
    explicit LoudnessFeed (GalleryProcessor& p) : target (dynamic_cast<juce::AudioParameterChoice&> (p.parameter ("limiter_target"))),
                                                   custom (p.parameter ("limiter_custom_target"))
    {
        meter.prepare (48000, 2);
    }
    juce::AudioParameterChoice& target;
    juce::RangedAudioParameter& custom;

    void push (const float* const* samples)
    {
        if (paused || monitoring) return;
        meter.process (samples, 2, 16);
    }
    plugkit::loudness::Reading readLoudness() override { return meter.reading(); }
    void restartLoudness() override
    {
        meter.resetIntegrated();
    }
    double loudnessTargetLufs() const override
    {
        return plugkit::loudness::targetLufs (static_cast<plugkit::loudness::Target> (target.getIndex()),
                                              custom.convertFrom0to1 (custom.getValue()));
    }
    void setMonitoring (bool monitor) { monitoring = monitor; }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool hold) override { paused = hold; }
    bool loudnessPaused() const override { return paused || monitoring; }

private:
    plugkit::loudness::Meter meter;
    bool monitoring = false, paused = false;
};

} // namespace gallery::preview
