// The Gate on a wet signal (plugkit/WetGate.h), keyed by Key Source: it passes the wet while the key is over Gate
// Threshold and closes to silence once it falls under; keyed from the dry input, the wet's own repeats never hold it
// open; a missing sidechain leaves it open; off, it leaves the wet bit for bit; it makes no click; and it never
// allocates once prepared.

#include "plugkit/KeySource.h"
#include "plugkit/KeyListen.h"
#include <limits>
#include "plugkit/WetGate.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{

using test::Channels;

constexpr double sampleRate = 48000.0;

int samplesOf (double ms) { return static_cast<int> (std::lround (ms * sampleRate / 1000.0)); }

// wet through a GateStage set to gate on a wet signal, keyed as source says by input or sidechain (or none), in runs.
Channels gatedWet (const GateSettings& gate, Channels wet, KeySource source, const Channels& input, const Channels* sidechain)
{
    GateStage stage;
    stage.prepare (sampleRate, static_cast<int> (wet.size()));
    stage.setSettings (gate, DetectionSource::External, {}, true);
    const int length = static_cast<int> (wet.front().size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        std::vector<float*> channels;
        for (auto& channel : wet)
            channels.push_back (channel.data() + start);
        std::vector<const float*> inputChannels, sidechainChannels;
        for (const auto& channel : input)
            inputChannels.push_back (channel.data() + start);
        const ConstAudioBlock inputPiece { inputChannels.data(), static_cast<int> (inputChannels.size()), size };
        ConstAudioBlock sidechainPiece;
        if (sidechain != nullptr)
        {
            for (const auto& channel : *sidechain)
                sidechainChannels.push_back (channel.data() + start);
            sidechainPiece = { sidechainChannels.data(), static_cast<int> (sidechainChannels.size()), size };
        }
        stage.startRun();
        stage.process ({ channels.data(), static_cast<int> (channels.size()), size },
                       keyBlock (source, inputPiece, sidechain != nullptr ? &sidechainPiece : nullptr));
    }
    return wet;
}

// A key at levelDb for seconds, then silence for silentSeconds.
Channels keyThenSilence (double levelDb, double seconds, double silentSeconds, int channels = 2)
{
    auto key = test::steadyLevel (channels, static_cast<int> (seconds * sampleRate), levelDb);
    for (auto& channel : key)
        channel.resize (channel.size() + static_cast<std::size_t> (silentSeconds * sampleRate), 0.0f);
    return key;
}

double peakDb (const Channels& audio, std::size_t from, std::size_t to)
{
    double peak = 0.0;
    for (const auto& channel : audio)
        for (auto i = from; i < to; ++i)
            peak = std::max (peak, static_cast<double> (std::abs (channel[i])));
    return 20.0 * std::log10 (peak);
}

} // namespace

TEST_CASE ("The wet Gate's settings: the plugin's Threshold and Release, a hard gate to silence, 1 ms attack, 10 ms hold unless set")
{
    const auto gate = wetGateSettings (true, -45.0, 300.0);
    CHECK (gate.on);
    CHECK (gate.mode == GateMode::Gate);
    CHECK (gate.thresholdDb == -45.0);
    CHECK (gate.releaseMs == 300.0);
    CHECK (gate.rangeDb == wetGateRangeDb);
    CHECK (gate.inverseRatio == 0.0);
    CHECK (gate.attackMs == 1.0);
    CHECK (gate.holdMs == 10.0);
    CHECK (wetGateSettings (true, -45.0, 300.0, 250.0).holdMs == 250.0);
    CHECK_FALSE (wetGateSettings (false, -45.0, 300.0).on);
}

TEST_CASE ("The wet Gate stays open for its Gate Hold after the key stops, then closes over Gate Release")
{
    const double holdMs = GENERATE (10.0, 250.0, 1000.0);
    const double releaseMs = 40.0;
    const auto input = keyThenSilence (-20.0, 0.3, 2.0);
    const auto wet = test::noise (2, static_cast<int> (input.front().size()));
    const auto out = gatedWet (wetGateSettings (true, -40.0, releaseMs, holdMs), wet, KeySource::Input, input, nullptr);

    // Open, bit for bit, until the key has been under Gate Threshold for Gate Hold: the level hold first lets the
    // key's Held Level fall (a few ms), so the hold starts a little after the key stops, never before.
    const auto stops = static_cast<std::size_t> (0.3 * sampleRate);
    const auto heldUntil = stops + static_cast<std::size_t> (samplesOf (holdMs));
    CHECK (std::equal (out[0].begin(), out[0].begin() + static_cast<std::ptrdiff_t> (heldUntil), wet[0].begin()));
    // Then closed within three Release times of the hold running out (plus the level hold's fall).
    const auto closed = heldUntil + static_cast<std::size_t> (samplesOf (20.0 + 3.0 * releaseMs));
    CHECK (peakDb (out, closed, closed + 4800) < -60.0);
}

TEST_CASE ("Keyed from the input, the wet Gate passes the repeats while the input plays and silences them once it stops")
{
    const double releaseMs = GENERATE (50.0, 200.0);
    // The wet goes on loud after the input stops, as a delay's repeats do: the Gate mustn't hear them.
    const auto input = keyThenSilence (-20.0, 0.5, 1.5);
    const auto wet = test::noise (2, static_cast<int> (input.front().size()));
    const auto out = gatedWet (wetGateSettings (true, -40.0, releaseMs), wet, KeySource::Input, input, nullptr);

    const auto stops = static_cast<std::size_t> (0.5 * sampleRate);
    CHECK (std::equal (out[0].begin(), out[0].begin() + static_cast<std::ptrdiff_t> (stops), wet[0].begin()));
    CHECK (std::equal (out[1].begin(), out[1].begin() + static_cast<std::ptrdiff_t> (stops), wet[1].begin()));
    // Level hold, Gate Hold, then Gate Release: within three Release times it is far under hearing, then silent.
    const auto closing = stops + static_cast<std::size_t> (samplesOf (20.0 + 3.0 * releaseMs));
    CHECK (peakDb (out, closing, closing + 4800) < -60.0);
    CHECK (peakDb (out, out[0].size() - 4800, out[0].size()) < -150.0);
}

TEST_CASE ("Keyed from the sidechain, the wet Gate follows the sidechain, not the input")
{
    const int length = samplesOf (1500.0);
    const auto input = test::steadyLevel (2, length, -6.0);
    const auto sidechain = keyThenSilence (-20.0, 0.3, 1.2, 1);
    const auto wet = test::noise (2, length);
    const auto out = gatedWet (wetGateSettings (true, -40.0, 100.0), wet, KeySource::Sidechain, input, &sidechain);
    const auto opened = static_cast<std::ptrdiff_t> (samplesOf (300.0));
    CHECK (std::equal (out[0].begin(), out[0].begin() + opened, wet[0].begin()));
    CHECK (peakDb (out, static_cast<std::size_t> (samplesOf (1000.0)), static_cast<std::size_t> (length)) < -150.0);
}

TEST_CASE ("With Key Source Sidechain and no sidechain connected, the wet Gate stays open, bit for bit")
{
    const int length = samplesOf (500.0);
    const auto input = test::constantLevel (2, length, -200.0);
    const auto wet = test::noise (2, length);
    CHECK (gatedWet (wetGateSettings (true, -40.0, 100.0), wet, KeySource::Sidechain, input, nullptr) == wet);
}

TEST_CASE ("Off, the wet Gate leaves the wet signal bit for bit, whatever the key")
{
    const int length = samplesOf (500.0);
    const auto input = keyThenSilence (-20.0, 0.1, 0.4);
    const auto wet = test::noise (2, length);
    CHECK (gatedWet (wetGateSettings (false, -40.0, 100.0), wet, KeySource::Input, input, nullptr) == wet);
}

TEST_CASE ("The wet Gate makes no click as it opens and closes")
{
    const int length = samplesOf (1200.0);
    const Channels wet { test::sine (1000.0, -6.0, sampleRate, length) };
    // The input in bursts, 200 ms on and 200 ms off.
    Channels input (1, std::vector<float> (static_cast<std::size_t> (length)));
    for (int i = 0; i < length; ++i)
        input[0][static_cast<std::size_t> (i)] = (i / samplesOf (200.0)) % 2 == 0 ? (i % 2 == 0 ? 0.1f : -0.1f) : 0.0f;
    const double releaseMs = GENERATE (20.0, 100.0);
    const auto out = gatedWet (wetGateSettings (true, -40.0, releaseMs), wet, KeySource::Input, input, nullptr);
    CHECK (test::discontinuity (out, 1000.0, sampleRate) < test::clickLimit);
}

TEST_CASE ("The wet Gate never allocates once prepared, whatever its key")
{
    const auto input = test::noise (2, runSamples);
    auto audio = input;
    const float* keyChannels[] = { input[0].data(), input[1].data() };
    const ConstAudioBlock key { keyChannels, 2, runSamples };
    GateStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 100.0), DetectionSource::External, {}, true);

    test::AllocationGuard guard;
    for (int run = 0; run < 1024; ++run)
    {
        if (run % 128 == 0)
            stage.setSettings (wetGateSettings (run % 256 == 0, run % 384 == 0 ? -10.0 : -60.0, 150.0), DetectionSource::External, {}, false);
        audio = input;
        float* channels[] = { audio[0].data(), audio[1].data() };
        stage.startRun();
        stage.process ({ channels, 2, runSamples }, keyBlock (run % 3 == 0 ? KeySource::Sidechain : KeySource::Input, key, nullptr));
    }
    CHECK (guard.allocations() == 0);
}

namespace
{

// A drum-like hit at peakDbfs: a 1 kHz tone that starts at once and falls at decayDbPerSecond, then silence, length
// ms in all, on two channels.
Channels hit (double peakDbfs, double decayDbPerSecond, double lengthMs)
{
    const int n = samplesOf (lengthMs);
    Channels key (2, std::vector<float> (static_cast<std::size_t> (n)));
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sampleRate;
        const double db = peakDbfs - decayDbPerSecond * t;
        const double v = db < -120.0 ? 0.0 : decibelsToGain (db) * std::sin (2.0 * 3.141592653589793 * 1000.0 * t);
        key[0][static_cast<std::size_t> (i)] = key[1][static_cast<std::size_t> (i)] = static_cast<float> (v);
    }
    return key;
}

// The wet's mean level, as a gain, over ms from fromMs, for a wet of ones.
double openShare (const Channels& wet, double fromMs, double ms)
{
    const auto from = static_cast<std::size_t> (samplesOf (fromMs)), count = static_cast<std::size_t> (samplesOf (ms));
    double sum = 0.0;
    for (std::size_t i = from; i < from + count; ++i)
        sum += std::abs (wet[0][i]);
    return sum / static_cast<double> (count);
}

} // namespace

TEST_CASE ("Auto Gate opens on a hit and closes after Gate Hold on its falling tail, alike at -10, -20 and -30 dBFS")
{
    // A hit whose ring falls 120 dB a second: 24 dB under its own peak (18 dB and the hysteresis) by 200 ms.
    // Gate Hold 100 ms, so Gate Release 33 ms: closed to silence well before 500 ms.
    const double peak = GENERATE (-10.0, -20.0, -30.0);
    CAPTURE (peak);
    const auto key = hit (peak, 120.0, 800.0);
    Channels wet (2, std::vector<float> (key[0].size(), 1.0f));
    const auto gated = gatedWet (wetGateSettings (true, 0.0, 999.0, 100.0, true), wet, KeySource::Input, key, nullptr);
    // Open within a few ms of the hit, and while it rings.
    CHECK (openShare (gated, 3.0, 5.0) > 0.95);
    CHECK (openShare (gated, 50.0, 100.0) > 0.99);
    // Closed to silence once the tail has fallen far enough and Gate Hold and Gate Release have passed.
    CHECK (openShare (gated, 500.0, 200.0) < 1.0e-6);
}

TEST_CASE ("Auto Gate holds a sustained note open without chatter, and a note under its floor never opens it")
{
    const int n = samplesOf (2000.0);
    Channels key (2, std::vector<float> (static_cast<std::size_t> (n)));
    for (int i = 0; i < n; ++i)
        key[0][static_cast<std::size_t> (i)] = key[1][static_cast<std::size_t> (i)] =
            static_cast<float> (decibelsToGain (-24.0) * std::sin (2.0 * 3.141592653589793 * 220.0 * i / sampleRate));
    Channels wet (2, std::vector<float> (static_cast<std::size_t> (n), 1.0f));
    const auto gated = gatedWet (wetGateSettings (true, 0.0, 999.0, 50.0, true), wet, KeySource::Input, key, nullptr);
    // After its first millisecond, never lowered.
    float lowest = 1.0f;
    for (auto i = static_cast<std::size_t> (samplesOf (10.0)); i < gated[0].size(); ++i)
        lowest = std::min (lowest, gated[0][i]);
    CHECK (lowest > 0.999f);

    Channels quiet (2, std::vector<float> (static_cast<std::size_t> (n)));
    for (int i = 0; i < n; ++i)
        quiet[0][static_cast<std::size_t> (i)] = quiet[1][static_cast<std::size_t> (i)] =
            static_cast<float> (decibelsToGain (autoGateFloorDb - 10.0) * std::sin (2.0 * 3.141592653589793 * 220.0 * i / sampleRate));
    Channels wet2 (2, std::vector<float> (static_cast<std::size_t> (n), 1.0f));
    const auto shut = gatedWet (wetGateSettings (true, 0.0, 999.0, 50.0, true), wet2, KeySource::Input, quiet, nullptr);
    CHECK (openShare (shut, 500.0, 1000.0) < 1.0e-6);
}

TEST_CASE ("Auto Gate's Release is a third of Gate Hold, within 10 to 300 ms, and its threshold follows the key")
{
    CHECK (autoGateReleaseMs (3.0) == autoGateReleaseMinMs);
    CHECK (std::abs (autoGateReleaseMs (150.0) - 50.0) < 1.0e-12);
    CHECK (autoGateReleaseMs (3000.0) == autoGateReleaseMaxMs);

    GateStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, true), DetectionSource::External, {}, true);
    CHECK (stage.isAutomatic());
    CHECK (stage.thresholdNowDb() == autoGateFloorDb);
    auto key = hit (-12.0, 0.0, 50.0);
    Channels wet (2, std::vector<float> (key[0].size(), 1.0f));
    std::vector<float*> w { wet[0].data(), wet[1].data() };
    std::vector<const float*> k { key[0].data(), key[1].data() };
    const ConstAudioBlock keyPiece { k.data(), 2, runSamples };
    stage.startRun();
    stage.process ({ w.data(), 2, runSamples }, &keyPiece);
    // A -12 dBFS sine's peak: the threshold 18 dB under it.
    CHECK (std::abs (stage.thresholdNowDb() - (-12.0 - autoGateDistanceDb)) < 0.5);

    // Off, the settings' own threshold.
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, false), DetectionSource::External, {}, true);
    CHECK_FALSE (stage.isAutomatic());
    CHECK (stage.thresholdNowDb() == -40.0);
}

TEST_CASE ("Auto Gate allocates nothing while it runs")
{
    GateStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, true), DetectionSource::External, {}, true);
    auto key = hit (-20.0, 120.0, 100.0);
    Channels wet (2, std::vector<float> (key[0].size(), 1.0f));
    std::vector<float*> w { wet[0].data(), wet[1].data() };
    std::vector<const float*> k { key[0].data(), key[1].data() };
    const ConstAudioBlock keyPiece { k.data(), 2, runSamples };
    test::AllocationGuard guard;
    stage.startRun();
    stage.process ({ w.data(), 2, runSamples }, &keyPiece);
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Key Listen glides between buses, silences missing keys and releases to the untouched mix")
{
    plugkit::KeyListen monitor;
    monitor.prepare (48000);
    constexpr int n = 4800;
    float left[n], right[n], internal[n], external[n];
    float* out[] { left, right };
    const float* in[] { internal }, *sc[] { internal, external };
    std::fill_n (internal, n, 0.25f);
    std::fill_n (external, n, -0.5f);
    auto run = [&] (bool listen, bool useSidechain, int count) {
        std::fill_n (left, n, 0.75f);
        std::fill_n (right, n, 0.5f);
        monitor.process (out, 2, n, in, 1, count ? sc : nullptr, count, useSidechain, listen);
    };
    run (false, false, 2);
    CHECK (left[0] == 0.75f);
    run (true, false, 2);
    CHECK (monitor.active());
    CHECK (left[0] > 0.74f);
    CHECK (left[n-1] == 0.25f);
    CHECK (right[n-1] == 0.25f);
    run (true, true, 2);
    CHECK (right[0] > 0.24f);
    CHECK (right[n-1] == -0.5f);
    monitor.process (out, 1, n, in, 1, sc, 2, true, true);
    CHECK (left[n-1] == -0.125f);
    external[0] = std::numeric_limits<float>::infinity();
    run (true, true, 2);
    CHECK (right[0] == 0);
    run (true, true, 0);
    CHECK (left[n-1] == 0);
    CHECK (right[n-1] == 0);
    run (false, false, 0);
    CHECK_FALSE (monitor.active());
    CHECK (left[n-1] == 0.75f);
    CHECK (right[n-1] == 0.5f);
}

namespace
{

struct AutoGateWindow
{
    double at300msDb;
    double at1200msDb;
};

// Runs a GateStage, prepared and set with Auto Gate (wetGateSettings (true, -40.0, 60.0, 100.0, true), snap)
// at a given rate, over a two-channel key of a 1 kHz sine at -12 dBFS for 100 ms, then -40 dBFS for 1100 ms,
// in runSamples pieces with a wet of ones. Returns the followed threshold read after the piece that ends at or
// just past 300 ms and at 1200 ms (200 ms and 1100 ms after the key falls).
AutoGateWindow autoGateWindow (GateStage& stage, double rate)
{
    const int total = static_cast<int> (std::lround (1200.0 * rate / 1000.0));
    const int fallsAt = static_cast<int> (std::lround (100.0 * rate / 1000.0));
    const int at300 = static_cast<int> (std::lround (300.0 * rate / 1000.0));
    Channels key (2, std::vector<float> (static_cast<std::size_t> (total)));
    for (int i = 0; i < total; ++i)
    {
        const double v = decibelsToGain (i < fallsAt ? -12.0 : -40.0) * std::sin (2.0 * 3.141592653589793 * 1000.0 * i / rate);
        key[0][static_cast<std::size_t> (i)] = key[1][static_cast<std::size_t> (i)] = static_cast<float> (v);
    }
    Channels wet (2, std::vector<float> (static_cast<std::size_t> (total), 1.0f));
    double at300msDb = 0.0, at1200msDb = 0.0;
    bool at300Read = false;
    for (int start = 0; start < total; start += runSamples)
    {
        const int size = std::min (runSamples, total - start);
        const int end = start + size;
        std::vector<float*> w { wet[0].data() + start, wet[1].data() + start };
        std::vector<const float*> k { key[0].data() + start, key[1].data() + start };
        const ConstAudioBlock keyPiece { k.data(), 2, size };
        stage.startRun();
        stage.process ({ w.data(), 2, size }, &keyPiece);
        if (! at300Read && end >= at300)
        {
            at300msDb = stage.thresholdNowDb();
            at300Read = true;
        }
        if (end >= total)
            at1200msDb = stage.thresholdNowDb();
    }
    return { at300msDb, at1200msDb };
}

} // namespace

TEST_CASE ("Auto Gate holds its followed threshold for its window after the key falls, then follows the quieter key")
{
    GateStage stage;
    stage.prepare (48000.0, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, true), DetectionSource::External, {}, true);
    const auto window = autoGateWindow (stage, 48000.0);
    // 200 ms after the key falls, the window still holds the -12 dBFS steps it followed: 18 dB under them.
    CHECK (std::abs (window.at300msDb - (-12.0 - autoGateDistanceDb)) < 0.5);
    // 1100 ms after the key falls, the window has turned over to the quieter key: 18 dB under -40 dBFS.
    CHECK (std::abs (window.at1200msDb - (-40.0 - autoGateDistanceDb)) < 0.5);
}

TEST_CASE ("Auto Gate's threshold goes back to its floor at prepare, and its window is the same in ms at 96 kHz")
{
    GateStage stage;
    stage.prepare (48000.0, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, true), DetectionSource::External, {}, true);
    const auto window = autoGateWindow (stage, 48000.0);
    // The run moved the threshold off the floor, so prepare has something to reset.
    CHECK (std::abs (window.at1200msDb - (-40.0 - autoGateDistanceDb)) < 0.5);
    stage.prepare (96000.0, 2);
    stage.setSettings (wetGateSettings (true, -40.0, 60.0, 100.0, true), DetectionSource::External, {}, true);
    CHECK (stage.thresholdNowDb() == autoGateFloorDb);
    const auto window96 = autoGateWindow (stage, 96000.0);
    CHECK (std::abs (window96.at300msDb - (-12.0 - autoGateDistanceDb)) < 0.5);
    CHECK (std::abs (window96.at1200msDb - (-40.0 - autoGateDistanceDb)) < 0.5);
}
