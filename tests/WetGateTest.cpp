// The Gate on a wet signal (plugkit/WetGate.h), keyed by Key Source: it passes the wet while the key is over Gate
// Threshold and closes to silence once it falls under; keyed from the dry input, the wet's own repeats never hold it
// open; a missing sidechain leaves it open; off, it leaves the wet bit for bit; it makes no click; and it never
// allocates once prepared.

#include "plugkit/KeySource.h"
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
