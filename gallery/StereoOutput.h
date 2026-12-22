#pragma once

#include "GalleryProcessor.h"
#include "plugkit/MeasuredAutoGain.h"
#include "plugkit/NoteValue.h"
#include "plugkit/OutputLevelTap.h"
#include "plugkit/OutputStage.h"
#include "plugkit/ui/OutputLevelSource.h"
#include "plugkit/ui/OutputParameters.h"
#include <array>

namespace gallery::preview
{
// Each time effect caps the effective hold at one second even for longer notes.
inline double gateHoldMs (double freeMs, bool sync, int note, double bpm)
{
    if (! sync) return freeMs;
    return std::clamp (1000.0 * plugkit::noteSeconds (plugkit::noteValueAt (note, 18), bpm), 10.0, 1000.0);
}

// The Gallery runs these blocks silently on the message thread. Each channel
// has its own peak accumulator, 300 ms RMS window and latched clip light.
class StereoOutput final : public plugkit::ui::OutputLevelSource
{
public:
    explicit StereoOutput (GalleryProcessor& processor) : reader (processor.parameterState())
    {
        stage.prepare (48000, 2);
        gain.prepare (48000, 2, 2);
        for (auto& tap : taps) tap.prepare (48000);
    }

    void begin (bool bypass, bool listening = false)
    {
        measuring = ! bypass && ! listening;
        compensation = ! bypass && reader.autoGain() ? gain.correctionDb() : 0;
        stage.setSettings (bypass ? plugkit::OutputSettings {} : reader.read(), compensation, true);
    }

    // The caller supplies the plugin's bypass signal (dry for Gate, dry plus
    // the remaining wet tail for Delay). Neither applies output trim then.
    double process (plugkit::ConstAudioBlock input, plugkit::AudioBlock audio)
    {
        if (measuring)
        {
            gain.measureInput (input);
            gain.measureOutput ({ audio.channels, 2, audio.numSamples });
        }
        stage.process (audio);
        float peak = 0;
        for (size_t ch = 0; ch < taps.size(); ++ch)
        {
            const auto* samples = audio.channels[ch];
            taps[ch].process (samples, audio.numSamples);
            for (int i = 0; i < audio.numSamples; ++i)
            {
                peak = std::max (peak, std::abs (samples[i]));
                if (std::abs (samples[i]) > 1) clipped[ch] = true;
            }
        }
        return juce::Decibels::gainToDecibels (peak, -90.0f);
    }

    double autoGainDb() const { return compensation; }
    int outputLevelChannels() const override { return 2; }
    plugkit::OutputLevel readOutputLevel (int ch) override { return taps.at (static_cast<size_t> (ch)).read(); }
    bool isClipLit (int ch) const override { return clipped.at (static_cast<size_t> (ch)); }
    void clearClipLights() override { clipped.fill (false); }

private:
    plugkit::ui::OutputParameterReader reader;
    plugkit::MeasuredAutoGain gain;
    plugkit::OutputStage stage;
    std::array<plugkit::OutputLevelTap, 2> taps;
    std::array<bool, 2> clipped {};
    double compensation = 0;
    bool measuring = true;
};
}
