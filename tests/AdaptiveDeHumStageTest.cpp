// The adaptive de-hum: the profile is learned from the incoming audio, the notches follow a slow drift, and
// the whole bank runs behind a delay line — the detector, the track and the notches all work on the delayed
// audio, so the track describes exactly the samples the output contains. The stage is honest about the depth
// of that: the track is a bounded heuristic, and the confidence meter reports how certain the scan is in its
// peak.

#include "plugkit/AdaptiveDeHumStage.h"
#include "plugkit/DeHumStage.h"
#include "plugkit/GatedDeHumStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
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

    // The track follows the drift: the detector runs on the delayed audio, so by the end of the 4 s
    // input the track sits on the delayed input's position — the sweep at t = 2 s is 61 Hz (60 + 0.5*2).
    // The meter reports a confident peak.
    CHECK (std::abs (stage.bankReadout().trackedFundamentalHz - 61.0) < 2.0);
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
    // exercise the tracker's ramp lag. The detector runs on the delayed audio, so the track follows
    // the sweep position 2 s behind the global input clock.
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

    // The detector runs on the delayed audio, so by the end of the 4 s input the track sits on the
    // delayed input's sweep position — at t = 2 s (4 s - 2 s latency) the sweep is 77.5 Hz (55 + 45/2).
    CHECK (std::abs (stage.bankReadout().trackedFundamentalHz - 77.5) < 3.0);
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

TEST_CASE ("AdaptiveDeHum: a sweep within the scan band is attenuated in the tail of the delayed audio")
{
    // Regression: the detector ran on the live input while the notches were applied to the delayed audio,
    // so the track followed the sweep position 2 s ahead of the audio being processed — the notches sat
    // on a stale frequency and the sweep was attenuated by only 0.11 dB. After the fix the detector runs
    // on the delayed audio, the track follows the delayed sweep position (~77.5 Hz at t = 2 s), and the
    // notches cut the tail substantially.
    const double sampleRate = 48000.0;
    const double latencySec = 2.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        const double phase = 2.0 * std::numbers::pi
            * (55.0 * t + (100.0 - 55.0) / 2.0 * (t * t) / 4.0);
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (phase));
    }

    AdaptiveDeHumStage stage (latencySec);
    const auto audio = played (profile (60.0, 4), source, 2, sampleRate, latencySec, &stage);

    const auto r = stage.bankReadout();
    CHECK (std::abs (r.trackedFundamentalHz - 77.5) < 3.0);
    CHECK (r.confidence > 0.5);

    const auto inputTail = tailOf (source, tail);
    const auto outputTail = tailOf (audio.front(), tail);
    const double inRms = rms (inputTail);
    const double outRms = rms (outputTail);
    INFO ("sweep tail: in=" << inRms << " out=" << outRms << " ratio=" << inRms / outRms);
    // Fixed behavior measured 2.48 (7.9 dB) in the tail; the buggy behavior measured 1.01.
    CHECK (inRms / outRms >= 1.6);
}

TEST_CASE ("AdaptiveDeHum: a flat band holds confidence low over many windows, a clean tone is confident")
{
    // Regression: the confidence was a raw ratio between the winner and the total power, so broadband
    // noise scored 0.5-0.9 in the majority of windows (76/100 in the review's measurement) and the
    // track moved onto stale peaks. After the fix the confidence is the winner's prominence over the
    // broadband median of the other bins, gated by three consecutive confident windows, so white noise
    // scores well under 10 % of windows at or above the 0.5 floor while a clean tone clears it every
    // window. Both sides are asserted over the same number of windows for a fair comparison.
    const double sampleRate = 48000.0;
    // Short latency so the readable window covers the audio almost entirely.
    const double latencySec = 0.05;
    const int numSamples = 8 * 48000;

    // Read once per scan window — the window the stage actually applies, fixed by duration, not by
    // a sample count. (At 48 kHz the 85 ms window is 4,080 samples, not 4,096.)
    const int scanWindowSamples = std::max (256, static_cast<int> (std::round (adaptiveDeHumScanWindowSeconds * sampleRate)));

    auto runMany = [&] (const std::vector<float>& source)
    {
        AdaptiveDeHumSettings settings = profile (60.0, 4);
        AdaptiveDeHumStage stage (latencySec);
        stage.prepare (sampleRate, 1);
        stage.setSettings (settings, true);
        std::vector<float> audio (source.begin(), source.end());
        int windows = 0, confident = 0, nextRead = 0;
        for (int start = 0; start < numSamples; start += runSamples)
        {
            const int size = std::min (runSamples, numSamples - start);
            stage.startRun ();
            std::vector<float*> channels { audio.data() + start };
            AudioBlock block { channels.data(), 1, size };
            stage.process (block);
            // Read once per scan window once the (tiny) delay fill has passed.
            if (start >= static_cast<int> (latencySec * sampleRate) + 10000 && start >= nextRead)
            {
                nextRead = start + scanWindowSamples;
                ++windows;
                if (stage.bankReadout().confidence >= 0.5) ++confident;
            }
        }
        return std::pair<int, int> (windows, confident);
    };

    // Seeded white noise: the false-positive rate is the honest flip side of the drift test's.
    const auto noise = test::noise (1, numSamples, 42);
    auto [noiseWindows, noiseConfident] = runMany (noise[0]);
    INFO ("white noise: " << noiseWindows << " windows, " << noiseConfident << " confident");
    CHECK (noiseWindows > 50);
    CHECK (static_cast<double> (noiseConfident) / noiseWindows < 0.10);

    // A clean 60 Hz tone in the same band: every window is confident.
    const auto tone = test::sine (60.0, -20.0, sampleRate, numSamples);
    auto [toneWindows, toneConfident] = runMany (tone);
    INFO ("clean tone: " << toneWindows << " windows, " << toneConfident << " confident");
    CHECK (toneWindows > 50);
    CHECK (toneConfident == toneWindows);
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

TEST_CASE ("AdaptiveDeHum: zero latency by default, configurable at construction")
{
    // The latency default is zero — the detector, the track and the notches all run on the same
    // (in-place) audio, and the stage reports nothing to wait for. A consumer that needs the
    // vendor-documented archival fixed processing delay passes the delay at construction; the stage keeps it
    // through bypass and the delay line report is honest either way.
    const double sampleRate = 48000.0;

    AdaptiveDeHumStage zeroLatency;
    zeroLatency.prepare (sampleRate, 1);
    zeroLatency.setSettings (profile (60.0, 4), true);
    CHECK (zeroLatency.latencySamples() == 0);

    AdaptiveDeHumStage delayed (2.0);
    delayed.prepare (sampleRate, 1);
    CHECK (delayed.latencySamples() == delaySamplesFor (2.0, sampleRate));

    // A zero-latency stage processes the live audio in place — not bit for bit (the notches shape
    // the hum), but the latency report is honest and the audio is processed the same pass.
    const auto source = test::sine (60.0, -20.0, sampleRate, 4800);
    zeroLatency.prepare (sampleRate, 1);
    zeroLatency.setSettings (profile (60.0, 4), true);
    Channels audio { source };
    for (int start = 0; start < static_cast<int> (source.size()); start += runSamples)
    {
        const int size = std::min (runSamples, static_cast<int> (source.size()) - start);
        zeroLatency.startRun ();
        std::vector<float*> channels { audio[0].data() + start };
        AudioBlock block { channels.data(), 1, size };
        zeroLatency.process (block);
    }
    CHECK (zeroLatency.latencySamples() == 0);
    CHECK (rms (audio.front()) < rms (source)); // the hum is attenuated, the audio is not untouched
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
        float* channels[] { audio[0].data() + start, audio[1].data() + start };
        AudioBlock block { channels, 2, size };
        stage.process (block);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("AdaptiveDeHum: the scan window tracks a 50 Hz tone at every sample rate")
{
    // Regression: the scan window was a fixed 4,096 samples — 85 ms at 48 kHz but 43 ms at 96 kHz and
    // 21 ms at 192 kHz (a fixed sample count the review flagged as lost tracking). The window is now
    // fixed by DURATION (~85 ms), so the Rayleigh resolution is ~11.7 Hz at every rate and the track
    // converges the same way everywhere. The wide band asserts the track converges in the tail of the
    // delayed audio; the narrow band asserts the same thing with the main-lobe guard active.
    const double latencySec = 0.05;
    const int numSamples = 4 * 44100; // 4 s at 44.1 kHz, scaled per rate below

    auto trackAt = [&] (double sampleRate, double bandFrom, double bandTo)
    {
        const int count = static_cast<int> (4.0 * sampleRate);
        auto settings = profile (60.0, 4);
        settings.trackMinHz = bandFrom;
        settings.trackMaxHz = bandTo;
        AdaptiveDeHumStage stage (latencySec);
        stage.prepare (sampleRate, 1);
        stage.setSettings (settings, true);
        std::vector<float> audio (static_cast<std::size_t> (count));
        for (auto& x : audio)
            x = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 50.0 * (static_cast<double> (0) / sampleRate)));
        // Re-generate the tone at the right frequency and amplitude (the loop above is a placeholder
        // shape; the tone is what drives the scan).
        for (int i = 0; i < count; ++i)
            audio[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 50.0 * static_cast<double> (i) / sampleRate));
        for (int start = 0; start < count; start += runSamples)
        {
            const int size = std::min (runSamples, count - start);
            stage.startRun ();
            std::vector<float*> channels { audio.data() + start };
            AudioBlock block { channels.data(), 1, size };
            stage.process (block);
        }
        return stage.bankReadout ();
    };

    for (const double sampleRate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto rWide = trackAt (sampleRate, 30.0, 120.0);
        INFO ("44.1-192 kHz, wide band "
            << 30.0 << "-" << 120.0 << ", " << sampleRate << " Hz, track=" << rWide.trackedFundamentalHz
            << ", confidence=" << rWide.confidence);
        CHECK (std::abs (rWide.trackedFundamentalHz - 50.0) < 3.0);
        CHECK (rWide.confidence > 0.5);

        const auto rNarrow = trackAt (sampleRate, 45.0, 75.0);
        INFO ("44.1-192 kHz, narrow band "
            << 45.0 << "-" << 75.0 << ", " << sampleRate << " Hz, track=" << rNarrow.trackedFundamentalHz
            << ", confidence=" << rNarrow.confidence);
        CHECK (std::abs (rNarrow.trackedFundamentalHz - 50.0) < 3.0);
        CHECK (rNarrow.confidence > 0.5);
    }
}

TEST_CASE ("AdaptiveDeHum: a too-narrow scan band holds the track instead of a stale peak")
{
    // The narrow-band guard: a band in which the winning peak's main lobe leaves fewer than the
    // minimum number of honest background bins cannot establish a reliable background — the defined
    // behaviour is to hold the track and report zero confidence, never move onto a stale peak.
    // The background is estimated beyond the band (one lobe width past each edge, so the bins right
    // outside the band are never inside the lobe) — the guard exists for bands so narrow that even
    // that extension cannot supply an honest floor. Two hertz wide (a 51 Hz tone): the lobe of the
    // peak excludes everything but ~3 bins, and the track is deliberately started OFF the tone
    // so the test discriminates "hold" from "converge".
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000;
    auto settings = profile (50.0, 4);
    settings.trackMinHz = 50.0;
    settings.trackMaxHz = 52.0;
    AdaptiveDeHumStage stage (0.05);
    stage.prepare (sampleRate, 1);
    stage.setSettings (settings, true);
    std::vector<float> audio (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        audio[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 51.0 * static_cast<double> (i) / sampleRate));
    for (int start = 0; start < numSamples; start += runSamples)
    {
        const int size = std::min (runSamples, numSamples - start);
        stage.startRun ();
        std::vector<float*> channels { audio.data() + start };
        AudioBlock block { channels.data(), 1, size };
        stage.process (block);
    }
    const auto r = stage.bankReadout ();
    INFO ("narrow-band guard: track=" << r.trackedFundamentalHz << ", confidence=" << r.confidence);
    CHECK (r.confidence < 0.5);
    CHECK (std::abs (r.trackedFundamentalHz - 50.0) < 0.5);
}

TEST_CASE ("AdaptiveDeHum: the narrow band tracks tones around its centre")
{
    // The review's narrow-band blind spot: with the background estimated only inside the band, a
    // peak near the centre of a 45-75 Hz band excluded every bin for the background — a 58 Hz tone
    // scored zero confidence and the notches never tracked. The background now extends one lobe
    // width past each band edge (peak selection stays inside the band), so the centre cases track.
    const double sampleRate = 48000.0;
    const double latencySec = 0.05;

    auto trackAt = [&] (double toneHz)
    {
        const int count = static_cast<int> (4.0 * sampleRate);
        auto settings = profile (60.0, 4);
        settings.trackMinHz = 45.0;
        settings.trackMaxHz = 75.0;
        AdaptiveDeHumStage stage (latencySec);
        stage.prepare (sampleRate, 1);
        stage.setSettings (settings, true);
        std::vector<float> audio (static_cast<std::size_t> (count));
        for (int i = 0; i < count; ++i)
            audio[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * toneHz * static_cast<double> (i) / sampleRate));
        for (int start = 0; start < count; start += runSamples)
        {
            const int size = std::min (runSamples, count - start);
            stage.startRun ();
            std::vector<float*> channels { audio.data() + start };
            AudioBlock block { channels.data(), 1, size };
            stage.process (block);
        }
        return stage.bankReadout ();
    };

    for (const double toneHz : { 58.0, 62.0 })
    {
        const auto r = trackAt (toneHz);
        INFO ("narrow band, " << toneHz << " Hz tone: track=" << r.trackedFundamentalHz
            << ", confidence=" << r.confidence);
        CHECK (std::abs (r.trackedFundamentalHz - toneHz) < 3.0);
        CHECK (r.confidence > 0.5);
    }
}

TEST_CASE ("AdaptiveDeHum: an effectively silent scan holds the track and reports no confidence")
{
    // Regression: the scan-side silence had no threshold — a -120 dBFS sine reads the same prominence
    // as a full-scale tone (the prominence model is ratio-based), so the tracker moved 60 -> 50.04 Hz
    // and confidence reads 1.0. The scan now reports zero confidence and holds the track on a silent
    // window — the same hold the gate applies downstream.
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000;
    auto settings = profile (60.0, 4);
    AdaptiveDeHumStage stage (0.05);
    stage.prepare (sampleRate, 1);
    stage.setSettings (settings, true);
    std::vector<float> audio (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        audio[static_cast<std::size_t> (i)] = static_cast<float> (1.0e-6 * std::sin (2.0 * std::numbers::pi * 50.0 * static_cast<double> (i) / sampleRate));
    for (int start = 0; start < numSamples; start += runSamples)
    {
        const int size = std::min (runSamples, numSamples - start);
        stage.startRun ();
        std::vector<float*> channels { audio.data() + start };
        AudioBlock block { channels.data(), 1, size };
        stage.process (block);
    }
    const auto r = stage.bankReadout ();
    INFO ("silent scan: track=" << r.trackedFundamentalHz << ", confidence=" << r.confidence);
    CHECK (r.confidence < 0.5);
    CHECK (std::abs (r.trackedFundamentalHz - 60.0) < 0.5);
}

TEST_CASE ("AdaptiveDeHum: the confidence state resets through digital silence, and the track re-earns its move")
{
    // Regression: a scan with no bin inside the band (exact digital silence) returned early without
    // resetting the confidence state — the meter kept reporting 1.00 and the consecutive-window counter
    // kept its count, so when audio resumed the tracker moved straight toward the new tone, bypassing
    // the three-consecutive-window requirement. The winner-less return now resets confidence_,
    // consecutiveConfident_ and scanTotalPower_ like the other zero-confidence paths.
    const double sampleRate = 48000.0;
    const int windowSamples = std::max (256, static_cast<int> (std::round (adaptiveDeHumScanWindowSeconds * sampleRate)));
    auto settings = profile (50.0, 4);
    settings.trackMinHz = 45.0;
    settings.trackMaxHz = 75.0;
    AdaptiveDeHumStage stage (0.0);
    stage.prepare (sampleRate, 1);
    stage.setSettings (settings, true);

    const int toneSamples = 6 * windowSamples;     // 6 windows of a 50 Hz tone — track converges, confidence 1.0
    const int silenceSamples = 5 * windowSamples;  // 5 windows of exact digital silence
    const int returningSamples = 4 * windowSamples; // 4 windows of a 70 Hz tone — re-earn the move
    std::vector<float> audio (static_cast<std::size_t> (toneSamples + silenceSamples + returningSamples));
    for (int i = 0; i < toneSamples; ++i)
        audio[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 50.0 * static_cast<double> (i) / sampleRate));
    // Exact digital silence in the middle — the zeros stand; no samples are written.
    for (int i = 0; i < returningSamples; ++i)
        audio[static_cast<std::size_t> (toneSamples + silenceSamples + i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * 70.0 * static_cast<double> (i) / sampleRate));

    auto run = [&] (std::vector<float>& source, int offset, int length)
    {
        for (int start = 0; start < length; start += runSamples)
        {
            const int size = std::min (runSamples, length - start);
            stage.startRun ();
            std::vector<float*> channels { source.data() + offset + start };
            AudioBlock block { channels.data(), 1, size };
            stage.process (block);
        }
    };

    // Phase 1 — the tone: the track converges on 50 Hz, the confidence is high.
    run (audio, 0, toneSamples);
    const auto before = stage.bankReadout ();
    INFO ("tone: track=" << before.trackedFundamentalHz << ", confidence=" << before.confidence);
    CHECK (std::abs (before.trackedFundamentalHz - 50.0) < 2.0);
    CHECK (before.confidence > 0.5);

    // Phase 2 — exact digital silence: the confidence resets to zero and the track holds.
    run (audio, toneSamples, silenceSamples);
    const auto silent = stage.bankReadout ();
    INFO ("silence: track=" << silent.trackedFundamentalHz << ", confidence=" << silent.confidence);
    CHECK (silent.confidence == 0.0);
    CHECK (std::abs (silent.trackedFundamentalHz - before.trackedFundamentalHz) < 0.5);

    // Phase 3 — the 70 Hz tone: the track must NOT move on the first returning windows — the
    // three-consecutive-window requirement is re-earned from zero.
    run (audio, toneSamples + silenceSamples, 2 * windowSamples);
    const auto early = stage.bankReadout ();
    INFO ("returning 2 windows: track=" << early.trackedFundamentalHz << ", confidence=" << early.confidence);
    CHECK (early.confidence > 0.5);
    CHECK (std::abs (early.trackedFundamentalHz - silent.trackedFundamentalHz) < 2.0);

    // After the requirement is met, the track moves toward the new tone.
    run (audio, toneSamples + silenceSamples + 2 * windowSamples, 2 * windowSamples);
    const auto moved = stage.bankReadout ();
    INFO ("returning 4 windows: track=" << moved.trackedFundamentalHz << ", confidence=" << moved.confidence);
    CHECK (moved.trackedFundamentalHz > silent.trackedFundamentalHz + 1.0);
    CHECK (moved.confidence > 0.5);
}

TEST_CASE ("Hum detector attenuates acquired mains beneath harmonics and an unrelated tone")
{
    for (int rate : { 44100, 48000, 88200, 96000, 176400, 192000 })
        for (double hz : { 50., 60. })
        {
            CAPTURE (rate, hz);
            std::vector<float> x (3 * rate);
            const double step = 2 * std::numbers::pi / rate;
            for (int i = 0; i < 3 * rate; ++i)
            {
                double v = .02 * std::sin (997 * step * i);
                for (int k = 1; k <= 4; ++k)
                    v += .05 / k * std::sin (k * hz * step * i);
                x[i] = static_cast<float> (v);
            }
            const auto out = played (profile (110 - hz, 4), x, 1, rate, 0, nullptr);
            double re = 0, im = 0;
            for (int i = 3 * rate / 2; i < 3 * rate; ++i)
            {
                re += out[0][i] * std::cos (step * hz * i);
                im += out[0][i] * std::sin (step * hz * i);
            }
            const auto amplitude = 2 * std::hypot (re, im) / (1.5 * rate);
            CHECK (amplitude <= .05 * std::pow (10., -15. / 20));
        }
}

TEST_CASE ("DeHum: retuning an inactive bank matches a fresh bank without allocating")
{
    const auto play = [] (auto& bank, Channels& audio) {
        const auto length = static_cast<int> (audio.front().size());
        for (int start = 0; start < length; start += runSamples)
        {
            bank.startRun();
            float* channels[] { audio[0].data() + start, audio[1].data() + start };
            bank.process ({ channels, 2, std::min (runSamples, length - start) });
        }
    };
    const auto verify = [&] (auto& bank, auto& fresh, auto oldSettings, auto nextSettings) {
        bank.prepare (48000, 2);
        bank.setSettings (oldSettings, true);
        Channels audio { test::sine (50, -19, 48000, 36781), test::sine (100, -20, 48000, 36781) };
        play (bank, audio);
        fresh.prepare (48000, 2);
        fresh.setSettings (nextSettings, true);
        Channels expected { test::sine (60, -41, 48000, 25601), test::sine (120, -42, 48000, 25601) };
        audio = expected;
        play (fresh, expected);
        {
            plugkit::test::AllocationGuard guard;
            bank.retune (nextSettings);
            play (bank, audio);
            CHECK (guard.allocations() == 0);
        }
        CHECK (audio == expected);
    };
    DeHumStage fixed, newFixed;
    verify (fixed, newFixed, DeHumSettings { true, 50, 32, 48, 60 }, DeHumSettings { true, 60, 4, 16, 4 });
    GatedDeHumStage gated, newGated;
    verify (gated, newGated, GatedDeHumSettings { true, 50, 32, 48, 60, -90, 1 },
            GatedDeHumSettings { true, 60, 4, 16, 4, -30, 6 });
    AdaptiveDeHumStage adaptive, newAdaptive;
    auto settings = profile (60, 4, 16, 4, 6);
    settings.profileWindowSec = 60; // Force the maximum storage requirement.
    verify (adaptive, newAdaptive, profile (50, 32, 48, 60, 1), settings);
    CHECK (adaptive.bankReadout().confidence == newAdaptive.bankReadout().confidence);
    CHECK (adaptive.slotReadout (0).profileFloorDb == newAdaptive.slotReadout (0).profileFloorDb);
}

TEST_CASE ("DeHum: sustained control edits leave the gate and adaptive detector running")
{
    GatedDeHumStage gated;
    AdaptiveDeHumStage adaptive;
    gated.prepare (48000, 1);
    adaptive.prepare (48000, 1);
    GatedDeHumSettings gate { true, 60, 1, 30, 12, -15, 2 };
    auto track = profile (60, 1);
    gated.retune (gate);
    adaptive.retune (track);
    auto a = test::sine (60, -28, 48000, 96000);
    auto b = a;
    {
        plugkit::test::AllocationGuard guard;
        for (int i = 0; i < 96000; i += runSamples)
        {
            const bool alternate = i % (2 * runSamples) == 0;
            gate.q = track.q = alternate ? 12.01 : 12.0;
            gate.depthDb = track.depthDb = alternate ? 24.5 : 24.0;
            gate.hysteresisDb = track.hysteresisDb = alternate ? 2.5 : 3.0;
            gate.floorDb = i < 48000 ? -15.0 : -50.0;
            gated.updateControls (gate);
            adaptive.updateControls (track);
            gated.startRun();
            adaptive.startRun();
            const int n = std::min (runSamples, 96000 - i);
            float* first = a.data() + i;
            float* second = b.data() + i;
            gated.process ({ &first, 1, n });
            adaptive.process ({ &second, 1, n });
        }
        CHECK (guard.allocations() == 0);
    }
    CHECK_FALSE (gated.slotReadout (0).engaged);
    CHECK (gated.slotReadout (0).depthNowDb < 0.01);
    CHECK (adaptive.bankReadout().confidence > 0.5);
    CHECK (adaptive.slotReadout (0).profileFloorDb > -50);
}

TEST_CASE ("AdaptiveDeHum: odd scan windows and split runs match single-sample detection")
{
    // At 44.1 kHz each scan ends after 3749 samples, part way through a run.
    constexpr int rate = 44100;
    constexpr int length = rate + 3;
    const auto render = [=] (int piece) {
        AdaptiveDeHumStage stage;
        stage.prepare (rate, 2);
        stage.setSettings (profile(), true);
        Channels audio { test::sine (59.5, -22, rate, length), test::sine (119, -34, rate, length) };
        for (int start = 0; start < length; start += runSamples)
        {
            stage.startRun();
            const int end = std::min (start + runSamples, length);
            for (int i = start; i < end; i += piece)
            {
                float* channels[] { audio[0].data() + i, audio[1].data() + i };
                stage.process ({ channels, 2, std::min (piece, end - i) });
            }
        }
        return std::pair { std::move (audio), stage.bankReadout() };
    };
    const auto reference = render (1);
    REQUIRE (reference.second.confidence > 0.5);
    for (int size : { 5, 6, 7, runSamples })
    {
        CAPTURE (size);
        const auto result = render (size);
        CHECK (result.first == reference.first);
        CHECK (result.second.trackedFundamentalHz == reference.second.trackedFundamentalHz);
        CHECK (result.second.confidence == reference.second.confidence);
    }
}

TEST_CASE ("AdaptiveDeHum: each stereo notch keeps its own history across runs")
{
    // Before the first detector hop the coefficients are fixed. Each channel
    // must therefore match its own mono bank, including the impulse tail.
    constexpr int length = 127;
    constexpr double rate = 48000.0;
    const auto settings = profile (60.0, maxAdaptiveDeHumSlots);
    Channels audio (2, std::vector<float> (length));
    audio[0][0] = 0.5f;
    audio[1][runSamples + 1] = -0.25f;
    const auto left = played (settings, audio[0], 1, rate, 0.0, nullptr);
    const auto right = played (settings, audio[1], 1, rate, 0.0, nullptr);

    AdaptiveDeHumStage stereo;
    stereo.prepare (rate, 2);
    stereo.setSettings (settings, true);
    for (int start = 0; start < length; start += runSamples)
    {
        stereo.startRun();
        float* channels[] { audio[0].data() + start, audio[1].data() + start };
        stereo.process ({ channels, 2, std::min (runSamples, length - start) });
    }
    CHECK (audio[0] == left[0]);
    CHECK (audio[1] == right[0]);
}
