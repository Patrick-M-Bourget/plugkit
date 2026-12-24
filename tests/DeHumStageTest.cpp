// The static notch bank. Each Harmonic is a finite-depth notch (a matched design around its poles, with the target at
// DC, at the slot and at Nyquist), redesigned at the start of each run, the depth gliding to the target over the run;
// a slot at or above 90 % of Nyquist is skipped. Zero depth or an empty profile leaves the audio bit for bit.

#include "plugkit/DeHumStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;
using plugkit::test::Channels;

namespace
{

DeHumSettings profile (double fundamentalHz, int harmonics, double depthDb = 30.0, double q = 12.0)
{
    DeHumSettings s;
    s.enabled = true;
    s.fundamentalHz = fundamentalHz;
    s.harmonicCount = harmonics;
    s.depthDb = depthDb;
    s.q = q;
    return s;
}

// Plays a mono source on every channel, through the bank in runs, the way an Engine plays it (startRun, then process).
Channels played (const DeHumSettings& settings, const std::vector<float>& source, int numChannels, double sampleRate)
{
    DeHumStage stage;
    stage.prepare (sampleRate, numChannels);
    stage.setSettings (settings, true);
    Channels audio (static_cast<std::size_t> (numChannels), source);
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : audio)
            channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }
    return audio;
}

std::vector<float> tailOf (const std::vector<float>& v, int tail)
{
    return { v.end() - tail, v.end() };
}

double rms (const std::vector<float>& v)
{
    double sum = 0.0;
    for (const auto x : v)
        sum += static_cast<double> (x) * static_cast<double> (x);
    return std::sqrt (sum / v.size());
}

} // namespace

TEST_CASE ("DeHum: each harmonic of a hum is attenuated by the profile, and a high tone passes essentially unattenuated")
{
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000; // a rare enough settling time constant (Q 12 at 60 Hz settles in about a second),
    const int tail = 48000;           // in the last second of a 4 s run; the notch's startup transient is ignored

    for (int harmonic = 1; harmonic <= 4; ++harmonic)
    {
        const double frequency = 60.0 * harmonic;
        const auto source = test::sine (frequency, -20.0, sampleRate, numSamples);
        const auto audio = played (profile (60.0, 4, 30.0, 12.0), source, 2, sampleRate);
        INFO ("harmonic " << harmonic << " at " << frequency << " Hz");
        CHECK (rms (tailOf (audio.front(), tail)) < rms (tailOf (source, tail)) * 0.35); // at least 15 dB down
        CHECK (rms (tailOf (audio.back(), tail)) < rms (tailOf (source, tail)) * 0.35);
    }

    const auto tone = test::sine (4000.0, -20.0, sampleRate, numSamples);
    const auto audio = played (profile (60.0, 8, 30.0, 12.0), tone, 2, sampleRate);
    CHECK (rms (tailOf (audio.front(), tail)) > rms (tailOf (tone, tail)) * 0.9);
}

TEST_CASE ("DeHum: zero depth and an empty profile leave the audio bit for bit")
{
    const double sampleRate = 48000.0;
    const auto input = test::sine (60.0, -20.0, sampleRate, 4800);

    auto settings = profile (60.0, 8, 30.0, 12.0);
    settings.depthDb = 0.0;
    const auto audio1 = played (settings, input, 2, sampleRate);
    CHECK (audio1.front() == input);

    settings.depthDb = 30.0;
    settings.enabled = false;
    const auto audio2 = played (settings, input, 2, sampleRate);
    CHECK (audio2.front() == input);
}

TEST_CASE ("DeHum: slots at or above 90 % of Nyquist are skipped, and the bank has no latency")
{
    const double sampleRate = 48000.0; // Nyquist 24000 Hz; 20000 is below 0.9xNyquist
    const auto input = test::sine (20000.0, -20.0, sampleRate, 4800);
    DeHumStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (profile (20000.0, 8, 30.0, 12.0), true);
    stage.startRun();
    CHECK (stage.slotCount() == 1);
    CHECK (stage.latencySamples() == 0);
}

TEST_CASE ("DeHum: the bank applies the same filter to both channels")
{
    const double sampleRate = 48000.0;
    const auto source = test::sine (60.0, -20.0, sampleRate, 4800);
    DeHumStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (profile (60.0, 8, 30.0, 12.0), true);
    Channels audio;
    audio.emplace_back (source);
    audio.emplace_back (source.begin(), source.end());
    for (std::size_t i = 0; i < audio[1].size(); ++i)
        audio[1][i] = static_cast<float> (static_cast<double> (audio[1][i]) + 1.0e-6);

    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }
    // Both channels get a bit-identical (same coefficients, same state) filter; only the input difference shows.
    double worst = 0.0;
    for (std::size_t i = 0; i < source.size(); ++i)
        worst = std::max (worst, static_cast<double> (std::abs (audio[0][i] - audio[1][i])));
    CHECK (worst < 3.5e-6);
}

TEST_CASE ("DeHum: process allocates nothing")
{
    const auto source = test::sine (60.0, -20.0, 48000.0, 4800);
    DeHumStage stage;
    stage.prepare (48000.0, 2);
    stage.setSettings (profile (60.0, 8, 30.0, 12.0), true);
    Channels audio { source, source };

    plugkit::test::AllocationGuard guard;
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun();
        float* channels[] { audio[0].data() + start, audio[1].data() + start };
        AudioBlock block { channels, 2, size };
        stage.process (block);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("DeHum: restoring depth after zero never replays old samples")
{
    DeHumStage bank;
    bank.prepare (48000, 1);
    DeHumSettings settings { true, 50, 8, 30, 12 };
    bank.retune (settings);
    float samples[runSamples] {};
    float* channel = samples;
    samples[runSamples - 1] = 0.5f;
    bank.startRun();
    bank.process ({ &channel, 1, runSamples });
    samples[runSamples - 1] = 0.0f;
    for (double depth : { 0.0, 30.0 })
    {
        settings.depthDb = depth;
        bank.setSettings (settings, true);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        for (float value : samples) CHECK (value == 0.0f);
    }
}

TEST_CASE ("DeHum: switching the bank off without depth zero never replays old samples on")
{
    DeHumStage bank;
    bank.prepare (48000, 1);
    DeHumSettings settings { true, 50, 8, 30, 12 };
    bank.retune (settings);
    float samples[runSamples] {};
    float* channel = samples;
    samples[runSamples - 1] = 0.5f;
    bank.startRun();
    bank.process ({ &channel, 1, runSamples });
    samples[runSamples - 1] = 0.0f;

    SECTION ("disabled, gliding to zero")
    {
        settings.enabled = false;
        bank.setSettings (settings, false);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 0);
        settings.enabled = true;
        bank.setSettings (settings, true);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 8);
        for (float value : samples) CHECK (value == 0.0f);
    }

    SECTION ("harmonicCount 0")
    {
        settings.harmonicCount = 0;
        bank.setSettings (settings, false);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 0);
        settings.harmonicCount = 8;
        bank.setSettings (settings, false);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 8);
        for (float value : samples) CHECK (value == 0.0f);
    }

    SECTION ("fundamental above 90 % of Nyquist")
    {
        settings.fundamentalHz = 22000;
        bank.setSettings (settings, false);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 0);
        settings.fundamentalHz = 50;
        bank.setSettings (settings, false);
        bank.startRun();
        bank.process ({ &channel, 1, runSamples });
        CHECK (bank.slotCount() == 8);
        for (float value : samples) CHECK (value == 0.0f);
    }
}
