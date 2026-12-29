#pragma once

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <cmath>

namespace plugkit::test
{
// A silent stereo track and an audible external key expose even one leaked
// monitoring sample. Switch render modes without preparing the processor again.
inline void checkOfflineAudition (juce::AudioProcessor& processor)
{
    constexpr int count = 257;
    processor.prepareToPlay (48000.0, count);
    juce::AudioBuffer<float> audio (4, count);
    juce::MidiBuffer midi;
    double phase = 0;
    const auto play = [&] {
        audio.clear();
        for (int i = 0; i < count; ++i)
        {
            const float sample = static_cast<float> (0.25 * std::sin (phase));
            phase += 0.12;
            audio.setSample (2, i, sample);
            audio.setSample (3, i, sample);
        }
        processor.processBlock (audio, midi);
        return std::max (audio.getMagnitude (0, 0, count), audio.getMagnitude (1, 0, count));
    };
    for (bool offline : { false, true, false })
    {
        CAPTURE (offline);
        processor.setNonRealtime (offline);
        float peak = 0;
        for (int block = 0; block < 32; ++block)
        {
            peak = play();
            if (offline) REQUIRE (peak < 1.0e-7f);
        }
        if (! offline) REQUIRE (peak > 0.01f);
    }
    processor.releaseResources();
}
} // namespace plugkit::test
