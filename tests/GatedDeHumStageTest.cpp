// The gated notch bank. Each slot watches the energy at its own centre frequency over a fixed window; when the
// energy reads louder than the profile (the sound there is then something wanted), the notch closes, the depth
// glides to 0 and the signal passes; when the energy is at or under the profile, the notch engages. The notch
// is centred on a fixed frequency, so the hum is tracked only as closely as the profile describes — a drifting
// hum is not tracked, and the readout reports what is engaged and at what frequency.

#include "plugkit/GatedDeHumStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;
using plugkit::test::Channels;

namespace
{

GatedDeHumSettings profile (double fundamentalHz, int harmonics, double depthDb = 30.0, double q = 12.0,
                            double floorDb = -20.0, double hysteresisDb = 3.0)
{
    GatedDeHumSettings s;
    s.enabled = true;
    s.fundamentalHz = fundamentalHz;
    s.harmonicCount = harmonics;
    s.depthDb = depthDb;
    s.q = q;
    s.floorDb = floorDb;
    s.hysteresisDb = hysteresisDb;
    return s;
}

// Plays a mono source on every channel, through the bank in runs, the way an Engine plays it. The stage is kept
// alive in `stageOut` (optional) so a caller can read the readout after the fact.
Channels played (const GatedDeHumSettings& settings, const std::vector<float>& source, int numChannels,
                 double sampleRate, GatedDeHumStage* stageOut = nullptr)
{
    GatedDeHumStage stage;
    stage.prepare (sampleRate, numChannels);
    stage.setSettings (settings, true);
    Channels audio (static_cast<std::size_t> (numChannels), source);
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

TEST_CASE ("GatedDeHum: a steady buzz engages and attenuates, a high tone passes, the readout says what is engaged")
{
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    // A 60 Hz buzz at -20 dBFS with a profile at -20 and 3 dB hysteresis: the read sits in the hold band, so
    // the notch stays engaged — full reduction.
    const auto buzz = test::sine (60.0, -20.0, sampleRate, numSamples);
    const auto audio = played (profile (60.0, 4, 30.0, 12.0, -20.0, 3.0), buzz, 2, sampleRate);
    CHECK (rms (tailOf (audio.front(), tail)) < rms (tailOf (buzz, tail)) * 0.35);

    // The readout: the slot is at 60 Hz and engaged, and its read sits near the tone's own level.
    GatedDeHumStage stage;
    const auto audio2 = [&] (const std::vector<float>& src) {
        return played (profile (60.0, 4, 30.0, 12.0, -20.0, 3.0), src, 2, sampleRate, &stage);
    };
    const auto _ = audio2 (buzz);
    CHECK (stage.slotReadout (0).frequencyHz == 60.0);
    CHECK (stage.slotReadout (0).engaged);
    CHECK (stage.slotReadout (0).readDb > -25.0);
    CHECK (stage.slotReadout (0).readDb < -15.0);
    CHECK (stage.engagedCount() >= 1);

    // A 4 kHz tone: no slot is near it, so it passes essentially unattenuated.
    const auto tone = test::sine (4000.0, -20.0, sampleRate, numSamples);
    const auto audio3 = played (profile (60.0, 4, 30.0, 12.0, -20.0, 3.0), tone, 2, sampleRate);
    CHECK (rms (tailOf (audio3.front(), tail)) > rms (tailOf (tone, tail)) * 0.9);
}

TEST_CASE ("GatedDeHum: a strong wanted tone at the slot opens that notch and passes, while the buzz stays engaged")
{
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000;
    const int tail = 48000;

    // The hum is 60 Hz, the wanted tone is a 240 Hz harmonic (4 x the fundamental) at -5 dBFS. The profile is
    // set at -20 (the quiet-section 60 Hz read) with 3 dB hysteresis, so the read at the 240 Hz slot is -5 —
    // well above -17 — and that slot closes. The 60 Hz slot keeps the steady buzz engaged.
    GatedDeHumSettings settings = profile (60.0, 4, 30.0, 12.0, -20.0, 3.0);
    const auto hum = test::sine (60.0, -20.0, sampleRate, numSamples);
    const auto wanted = test::sine (240.0, -5.0, sampleRate, numSamples);
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
        source[static_cast<std::size_t> (i)] = static_cast<float> (static_cast<double> (hum[static_cast<std::size_t> (i)]) + static_cast<double> (wanted[static_cast<std::size_t> (i)]));

    const auto audio = played (settings, source, 2, sampleRate);

    double humPart = 0.0, wantedPart = 0.0;
    for (int i = 0; i < tail; ++i)
    {
        const double sample = static_cast<double> (audio[0][static_cast<std::size_t> (numSamples - tail + i)]);
        humPart += sample * static_cast<double> (hum[static_cast<std::size_t> (numSamples - tail + i)]);
        wantedPart += sample * static_cast<double> (wanted[static_cast<std::size_t> (numSamples - tail + i)]);
    }
    const double want = tail * std::pow (rms (tailOf (wanted, tail)), 2.0);
    const double buzz = tail * std::pow (rms (tailOf (hum, tail)), 2.0);
    CHECK (wantedPart / want > 0.9);   // the wanted tone is essentially whole
    CHECK (humPart / buzz < 0.35);     // the buzz is still attenuated
}

TEST_CASE ("GatedDeHum: a drifting hum is not tracked, and the readout says so")
{
    // The hum drifts 30 -> 50 Hz, never near a slot held at 60 Hz. The notch does not track it: the tail is not
    // attenuated to the 60 Hz level, and the readout reports the 60 Hz slot as engaged and centred on 60 Hz.
    const double sampleRate = 48000.0;
    const int numSamples = 4 * 48000;
    std::vector<float> source (static_cast<std::size_t> (numSamples));
    for (int i = 0; i < numSamples; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        const double drift = 30.0 + 20.0 * (t / 4.0); // 30 Hz at t = 0, 50 Hz at t = 4 s
        source[static_cast<std::size_t> (i)] = static_cast<float> (0.1 * std::sin (2.0 * std::numbers::pi * drift * t));
    }

    GatedDeHumStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (profile (60.0, 2, 30.0, 12.0, -20.0, 3.0), true);
    Channels audio (2, source);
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

    CHECK (stage.slotReadout (0).frequencyHz == 60.0);
    CHECK (stage.slotReadout (0).engaged);
    CHECK (rms (tailOf (audio.front(), 48000)) > rms (tailOf (source, 48000)) * 0.5);
}

TEST_CASE ("GatedDeHum: zero depth and an empty profile leave the audio bit for bit")
{
    const double sampleRate = 48000.0;
    const auto input = test::sine (60.0, -20.0, sampleRate, 4800);

    auto settings = profile (60.0, 8, 30.0, 12.0, -20.0, 3.0);
    settings.depthDb = 0.0;
    const auto audio1 = played (settings, input, 2, sampleRate);
    CHECK (audio1.front() == input);

    settings.depthDb = 30.0;
    settings.enabled = false;
    const auto audio2 = played (settings, input, 2, sampleRate);
    CHECK (audio2.front() == input);
}

TEST_CASE ("GatedDeHum: slots at or above 90 % of Nyquist are skipped, and the bank has no latency")
{
    const double sampleRate = 48000.0;
    GatedDeHumStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (profile (22000.0, 1, 30.0, 12.0, -20.0, 3.0), true);
    stage.startRun();
    CHECK (stage.slotCount() == 0);
    CHECK (stage.latencySamples() == 0);
}

TEST_CASE ("GatedDeHum: the bank applies the same filter to both channels")
{
    const double sampleRate = 48000.0;
    const auto source = test::sine (60.0, -20.0, sampleRate, 4800);
    GatedDeHumStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings (profile (60.0, 8, 30.0, 12.0, -20.0, 3.0), true);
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
    double worst = 0.0;
    for (std::size_t i = 0; i < source.size(); ++i)
        worst = std::max (worst, static_cast<double> (std::abs (audio[0][i] - audio[1][i])));
    CHECK (worst < 3.5e-6);
}

TEST_CASE ("GatedDeHum: process allocates nothing")
{
    const auto source = test::sine (60.0, -20.0, 48000.0, 4800);
    GatedDeHumStage stage;
    stage.prepare (48000.0, 2);
    stage.setSettings (profile (60.0, 8, 30.0, 12.0, -20.0, 3.0), true);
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

TEST_CASE ("Hum detector holds both histories at the floor across sample rates")
{
    for (int rate : { 44100, 48000, 88200, 96000, 176400, 192000 })
        for (double hz : { 50., 60. })
            for (bool open : { false, true })
            {
                CAPTURE (rate, hz, open);
                auto x = test::sine (hz, -60, rate, 2 * rate);
                const auto lead = test::sine (hz, open ? -36 : -76, rate, rate);
                std::copy (lead.begin(), lead.end(), x.begin());
                GatedDeHumStage stage;
                const auto out = played (profile (hz, 4, 30, 12, -60, 3), x, 1, rate, &stage);
                const auto ratio = rms (tailOf (out[0], rate / 2)) / rms (tailOf (x, rate / 2));
                CHECK (stage.slotReadout (0).engaged == ! open);
                CHECK (std::abs (stage.slotReadout (0).readDb + 60) < 0.1);
                CHECK ((open ? ratio > 0.94 : ratio < 0.1));
            }
}

TEST_CASE ("GatedDeHum: slots turned back on never replay old samples")
{
    const double sampleRate = 48000.0;
    const int numSamples = runSamples;
    const auto zeros = [numSamples] { return std::vector<float> (static_cast<std::size_t> (numSamples), 0.0f); };

    auto runZeros = [&] (GatedDeHumStage& stage, Channels& audio) {
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data());
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), numSamples };
        stage.process (block);
    };

    // One run whose last sample is 0.5 on every channel, then backs that sample out again, so the
    // filter history behind it is what a later run of zeros must not replay.
    auto prime = [&] (GatedDeHumStage& stage, Channels& audio, const GatedDeHumSettings& settings) {
        stage.prepare (sampleRate, static_cast<int> (audio.size()));
        stage.retune (settings);
        for (auto& channel : audio)
        {
            channel.assign (static_cast<std::size_t> (numSamples), 0.0f);
            channel.back() = 0.5f;
        }
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : audio) channels.push_back (channel.data());
        AudioBlock block { channels.data(), static_cast<int> (channels.size()), numSamples };
        stage.process (block);
        for (auto& channel : audio)
            channel.back() = 0.0f;
    };

    auto profile8 = profile (50.0, 8, 30.0, 12.0, 0.0, 3.0);
    auto profile4 = profile (50.0, 4, 30.0, 12.0, 0.0, 3.0);

    // a. off, then on
    {
        GatedDeHumStage stage;
        Channels audio { zeros(), zeros() };
        prime (stage, audio, profile8);

        auto off = profile8;
        off.enabled = false;
        stage.setSettings (off, false);
        runZeros (stage, audio);
        CHECK (stage.slotCount() == 0);

        stage.setSettings (profile8, false);
        runZeros (stage, audio);
        CHECK (stage.slotCount() == 8);
        CHECK (audio[0] == zeros());
        CHECK (audio[1] == zeros());
    }

    // b. every harmonic above 0.9 Nyquist, then back
    {
        GatedDeHumStage stage;
        Channels audio { zeros(), zeros() };
        prime (stage, audio, profile8);

        stage.setSettings (profile (22000.0, 8, 30.0, 12.0, 0.0, 3.0), false);
        runZeros (stage, audio);
        CHECK (stage.slotCount() == 0);

        stage.setSettings (profile8, false);
        runZeros (stage, audio);
        CHECK (stage.slotCount() == 8);
        CHECK (audio[0] == zeros());
        CHECK (audio[1] == zeros());
    }

    // c. fewer harmonics, then more: compare with a twin that never saw the dropped slots
    {
        GatedDeHumStage bankA, bankB;
        Channels audioA { zeros() }, audioB { zeros() };
        prime (bankA, audioA, profile8);
        prime (bankB, audioB, profile4);

        bankA.setSettings (profile4, false);
        runZeros (bankA, audioA);
        bankB.setSettings (profile4, false);
        runZeros (bankB, audioB);

        bankA.setSettings (profile8, true);
        runZeros (bankA, audioA);
        bankB.setSettings (profile8, true);
        runZeros (bankB, audioB);

        CHECK (audioA[0] == audioB[0]);
    }
}
