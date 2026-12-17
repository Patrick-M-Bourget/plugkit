// The adaptive de-hum: the profile is learned from the incoming audio, the notches follow a slow drift, and
// the whole bank runs behind a lookahead delay — the detector hears the hum before it arrives. The stage is
// honest about the depth of that: the track is a bounded heuristic, and the confidence meter reports how
// certain the scan is in its peak.

#include "plugkit/AdaptiveDeHumStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;
using plugkit::test::Channels;

namespace
{

AdaptiveDeHumSettings profile (double fundamentalHz = 60.0, int harmonics = 8, double depthDb = 30.0,
                               double q = 12.0, double hysteresisDb = 3.0)
{
    AdaptiveDeHumSettings s;
    s.enabled = true;
    s.fundamentalHz = fundamentalHz;
    s.harmonicCount = harmonics;
    s.depthDb = depthDb;
    s.q = q;
    s.hysteresisDb = hysteresisDb;
    return s;
}

// Plays a source on every channel, in place, through the bank — the delay line included. The stage is
// returned by pointer for inspection afterwards.
Channels played (const AdaptiveDeHumSettings& settings, const std::vector<float>& source, int numChannels,
                 double sampleRate, double latencySec, AdaptiveDeHumStage* stageOut)
{
    AdaptiveDeHumStage stage (latencySec);
    stage.prepare (sampleRate, numChannels);
    stage.setSettings (settings, true);
    Channels audio (static_cast<std::size_t> (numChannels), source);
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }
    if (stageOut != nullptr) *stageOut = stage;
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

TEST_CASE ("AdaptiveDeHum: a slow-drifting hum is tracked and kept down, the meter says so")
{
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    // A sine drifting from 60 Hz to 62 Hz over the 4 s — the roadmap's archival drift.
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * (60.0 * t + 0.25 * t * t)));
    }

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (profile (60.0, 4), source, 2, sampleRate, latencySec, &stage);

    // The track follows the drift: by the end the tracker is within 1.5 Hz of the true 62 Hz, and the
    // meter reports a confident peak.
    CHECK (std::abs (stage.bankReadout().trackedFundamentalHz - 62.0) < 1.5);
    CHECK (stage.bankReadout().confidence > 0.3);

    // The output tail — the notched version of input [1 s, 2 s] — is far below the source.
    CHECK (rms (tailOf (audio.front(), tail)) < rms (tailOf (source, tail)) * 0.35);
}

TEST_CASE ("AdaptiveDeHum: a sweep within the scan band is tracked")
{
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int numSamples = 4 * 48000;

    // A sweep from 55 Hz to 100 Hz over 4 s — slow enough to stay in the scan band, fast enough to
    // exercise the tracker's ramp lag.
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        const double freq = 55.0 + (100.0 - 55.0) * (t / 4.0);
        // Phase must stay the integral of the instantaneous frequency: integrate to keep the sine honest.
        const double phase = 2.0 * std::numbers::pi
            * (55.0 * t + (100.0 - 55.0) / 2.0 * (t * t) / 4.0);
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (phase));
    }

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (profile (60.0, 4), source, 2, sampleRate, latencySec, &stage);

    // By the end of the sweep the track sits within 2 Hz of the true 100 Hz.
    CHECK (std::abs (stage.bankReadout().trackedFundamentalHz - 100.0) < 2.0);
}

TEST_CASE ("AdaptiveDeHum: a wanted tone at a harmonic passes while the buzz stays attenuated")
{
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    // A 60 Hz buzz at -20 dBFS, with a wanted 240 Hz tone at -5 dBFS from t = 1 s on.
    const auto buzz = test::sine (60.0, -20.0, sampleRate, numSamples);
    const auto wanted = test::sine (240.0, -5.0, sampleRate, numSamples - 48000);
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        source[static_cast<std::size_t> (i)] = buzz[static_cast<std::size_t> (i)];
    for (int i = 48000; i < numSamples; ++i)
        source[static_cast<std::size_t> (i)] = static_cast<float> (
            static_cast<double> (source[static_cast<std::size_t> (i)]) + static_cast<double> (wanted[static_cast<std::size_t> (i - 48000)]));

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (profile (60.0, 4), source, 2, sampleRate, latencySec, &stage);

    // The output tail is the notched version of input [1 s, 2 s] — the buzz and the wanted tone both
    // present. The gate at 240 Hz opens and the tone passes; the gate at 60 Hz stays shut and the buzz is
    // attenuated.
    const auto buzzTail = tailOf (buzz, tail);
    const auto wantedTail = tailOf (wanted, tail); // the wanted tone present in [1 s, 2 s]
    double wantedPart = 0.0, buzzPart = 0.0;
    for (int i = 0; i < tail; ++i)
    {
        const double sample = static_cast<double> (audio[0][static_cast<std::size_t> (numSamples - tail + i)]);
        wantedPart += sample * static_cast<double> (wantedTail[static_cast<std::size_t> (i)]);
        buzzPart += sample * static_cast<double> (buzzTail[static_cast<std::size_t> (i)]);
    }
    const double want = tail * std::pow (rms (wantedTail), 2.0);
    const double buzzPow = tail * std::pow (rms (buzzTail), 2.0);
    CHECK (wantedPart / want > 0.9);
    CHECK (buzzPart / buzzPow < 0.35);
}

TEST_CASE ("AdaptiveDeHum: an ambiguous scan band holds the start centre, the gate still works")
{
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    // A steady 60 Hz buzz with the scan band deliberately placed far away (300–500 Hz): the scan sees
    // nothing but spill, confidence stays low, and the track holds the start centre at 60 Hz.
    auto settings = profile (60.0, 4);
    settings.trackMinHz = 300.0;
    settings.trackMaxHz = 500.0;
    const auto buzz = test::sine (60.0, -20.0, sampleRate, numSamples);

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (settings, buzz, 2, sampleRate, latencySec, &stage);

    CHECK (std::abs (stage.bankReadout().trackedFundamentalHz - 60.0) < 0.5);
    CHECK (stage.bankReadout().confidence < 0.5);
    CHECK (rms (tailOf (audio.front(), tail)) < rms (tailOf (buzz, tail)) * 0.35);
}

TEST_CASE ("AdaptiveDeHum: disabled bypass passes the audio bit for bit, delayed and reported")
{
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int delaySamples = 96000;
    const auto source = test::sine (60.0, -20.0, sampleRate, 4 * 48000);

    auto settings = profile (60.0, 8);
    settings.enabled = false;

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (settings, source, 2, sampleRate, latencySec, &stage);

    CHECK (stage.latencySamples() == delaySamples);
    for (int i = delaySamples; i < static_cast<int> (source.size()); ++i)
        CHECK (audio[0][static_cast<std::size_t> (i)] == source[static_cast<std::size_t> (i - delaySamples)]);
}

TEST_CASE ("AdaptiveDeHum: slots at or above 90 % of Nyquist are skipped, the delay still runs")
{
    const double sampleRate = 48000.0;
    auto settings = profile (22000.0, 1);

    AdaptiveDeHumStage stage (2.0);
    const auto audio = played (settings, test::sine (22000.0, -20.0, sampleRate, 4800), 1, sampleRate, 2.0, &stage);

    CHECK (stage.slotCount() == 0);
    CHECK (stage.latencySamples() == 96000);
    CHECK (rms (audio.front()) < 1.0e-6); // the delay line is still filling, nothing is processed
}

TEST_CASE ("AdaptiveDeHum: both channels are filtered identically")
{
    const double sampleRate = 48000.0;
    const double latencySec = 0.05;
    const int length = 4800;
    const auto source = test::sine (60.0, -20.0, sampleRate, length);

    AdaptiveDeHumStage stage (latencySec);
    stage.prepare (sampleRate, 2);
    stage.setSettings (profile (60.0, 8), true);
    Channels audio;
    audio.emplace_back (source);
    audio.emplace_back (source.begin(), source.end());
    for (std::size_t i = 0; i < audio[1].size(); ++i)
        audio[1][i] = static_cast<float> (static_cast<double> (audio[1][i]) + 1.0e-6);

    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }

    double worst = 0.0;
    for (std::size_t i = 0; i < audio[0].size(); ++i)
        worst = std::max (worst, static_cast<double> (std::abs (audio[0][i] - audio[1][i])));
    CHECK (worst < 3.5e-6);
}

TEST_CASE ("AdaptiveDeHum: process allocates nothing")
{
    const auto source = test::sine (60.0, -20.0, 48000.0, 4800);
    AdaptiveDeHumStage stage (2.0);
    stage.prepare (48000.0, 2);
    stage.setSettings (profile (60.0, 8), true);
    Channels audio { source, source };

    plugkit::test::AllocationGuard guard;
    const int length = static_cast<int> (source.size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun ();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data() + start);
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), size };
        stage.process (block);
    }
}
