// The Ducker, delay1's wet ducking, and Key Source (plugkit/KeySource.h): no key ducks nothing, a loud steady key ducks
// by all of Depth and a key between Duck Floor and Duck Full by its share, at Duck Attack and Duck Release; Depth 0
// leaves the wet signal bit for bit; moving Depth and the key make no click; nothing allocates once prepared.

#include "plugkit/Ducker.h"
#include "plugkit/KeySource.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_approx.hpp>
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

DuckerSettings depth (double depthDb)
{
    DuckerSettings settings;
    settings.depthDb = depthDb;
    return settings;
}

// wet through a Ducker set to settings (snapped at prepare()), keyed by key (or none), in runs. At run changeAtRun, when
// given, it takes later's settings, gliding.
Channels ducked (const DuckerSettings& settings, Channels wet, const Channels* key, int changeAtRun = -1, const DuckerSettings& later = {})
{
    Ducker ducker;
    ducker.prepare (sampleRate);
    ducker.setSettings (settings, true);
    const int length = static_cast<int> (wet.front().size());
    for (int start = 0, run = 0; start < length; start += runSamples, ++run)
    {
        if (run == changeAtRun)
            ducker.setSettings (later, false);
        const int size = std::min (runSamples, length - start);
        ducker.startRun();
        std::vector<float*> channels;
        for (auto& channel : wet)
            channels.push_back (channel.data() + start);
        std::vector<const float*> keyChannels;
        ConstAudioBlock keyPiece;
        if (key != nullptr)
        {
            for (const auto& channel : *key)
                keyChannels.push_back (channel.data() + start);
            keyPiece = { keyChannels.data(), static_cast<int> (keyChannels.size()), size };
        }
        ducker.process ({ channels.data(), static_cast<int> (channels.size()), size }, key != nullptr ? &keyPiece : nullptr);
    }
    return wet;
}

// The Gain Reduction in dB at each sample, with a wet signal of 1.0 on every sample: what the Ducker lowered it by.
std::vector<double> reductionDb (const DuckerSettings& settings, const Channels* key, int length)
{
    const auto out = ducked (settings, test::constantLevel (1, length, 0.0), key);
    std::vector<double> reduction;
    for (const float sample : out.front())
        reduction.push_back (-20.0 * std::log10 (static_cast<double> (sample)));
    return reduction;
}

// A key at levelDb for seconds, then silence for silentSeconds.
Channels keyThenSilence (double levelDb, double seconds, double silentSeconds = 0.0, int channels = 1)
{
    auto key = test::steadyLevel (channels, static_cast<int> (seconds * sampleRate), levelDb);
    for (auto& channel : key)
        channel.resize (channel.size() + static_cast<std::size_t> (silentSeconds * sampleRate), 0.0f);
    return key;
}

} // namespace

TEST_CASE ("Key Source picks the dry input, or the sidechain, or none when no sidechain is connected")
{
    const float* in[] = { nullptr };
    const ConstAudioBlock input { in, 1, runSamples };
    const ConstAudioBlock sidechain { in, 2, runSamples };
    CHECK (keyBlock (KeySource::Input, input, &sidechain) == &input);
    CHECK (keyBlock (KeySource::Input, input, nullptr) == &input);
    CHECK (keyBlock (KeySource::Sidechain, input, &sidechain) == &sidechain);
    CHECK (keyBlock (KeySource::Sidechain, input, nullptr) == nullptr);
}

TEST_CASE ("The Ducker ducks nothing with no key, a silent key, or a key at or under Duck Floor")
{
    const auto wet = test::noise (2, samplesOf (500.0));
    const auto silent = test::constantLevel (1, samplesOf (500.0), -200.0);
    const auto quiet = test::steadyLevel (2, samplesOf (500.0), -51.0);
    const auto under = test::steadyLevel (1, samplesOf (500.0), -70.0);
    for (const Channels* key : { static_cast<const Channels*> (nullptr), &silent, &quiet, &under })
        CHECK (ducked (depth (24.0), wet, key) == wet);
}

TEST_CASE ("A loud steady key ducks by all of Depth, and a key between Duck Floor and Duck Full by its share")
{
    const auto [levelDb, share] = GENERATE (table<double, double> ({ { -10.0, 1.0 }, { -20.0, 1.0 }, { -35.0, 0.5 }, { -44.0, 0.2 }, { -50.0, 0.0 } }));
    const auto key = keyThenSilence (levelDb, 0.5);
    const auto reduction = reductionDb (depth (24.0), &key, static_cast<int> (key.front().size()));
    CHECK (reduction.back() == Catch::Approx (24.0 * share).margin (1.0e-3));
}

TEST_CASE ("The louder the key, the further the Ducker ducks, up to Depth")
{
    double previous = -1.0;
    for (double levelDb = -60.0; levelDb <= 0.0; levelDb += 2.0)
    {
        const auto key = keyThenSilence (levelDb, 0.4);
        const double reduction = reductionDb (depth (18.0), &key, static_cast<int> (key.front().size())).back();
        CHECK (reduction >= previous - 1.0e-9);
        CHECK (reduction <= 18.0 + 1.0e-6);
        previous = reduction;
    }
    CHECK (previous == Catch::Approx (18.0).margin (1.0e-3));
}

TEST_CASE ("A Depth under 0 acts as 0, and Duck Full at or under Duck Floor steps at Floor")
{
    // The Ducker takes a Depth under 0 as 0, and a Duck Full at or under Duck Floor as a step at Floor.
    SECTION ("a Depth under 0")
    {
        const int length = samplesOf (600.0);
        const auto wet = test::noise (1, length);
        const auto key = test::steadyLevel (1, length, -10.0);
        const int at = samplesOf (200.0) / runSamples;
        const auto toZero = ducked (depth (24.0), wet, &key, at, depth (0.0));
        const auto toUnder = ducked (depth (24.0), wet, &key, at, depth (-12.0));
        CHECK (toUnder == toZero);
        CHECK (toZero != wet);
        CHECK (ducked (depth (-12.0), wet, &key) == wet);
    }

    SECTION ("Duck Full at or under Duck Floor")
    {
        for (const double fullDb : { -30.0, -40.0 })
        {
            CAPTURE (fullDb);
            DuckerSettings settings = depth (24.0);
            settings.floorDb = -30.0;
            settings.fullDb = fullDb;
            for (const double levelDb : { -20.0, -29.9 })
            {
                const auto key = keyThenSilence (levelDb, 0.5);
                CHECK (reductionDb (settings, &key, static_cast<int> (key.front().size())).back() == Catch::Approx (24.0).margin (1.0e-3));
            }
            const auto key = keyThenSilence (-30.5, 0.5);
            for (const double reduction : reductionDb (settings, &key, static_cast<int> (key.front().size())))
                CHECK (reduction == 0.0);
        }
    }
}

TEST_CASE ("The loudest key channel keys it, and one gain goes on every wet channel")
{
    auto key = keyThenSilence (-80.0, 0.5, 0.0, 2);
    key[1] = test::steadyLevel (1, static_cast<int> (key[0].size()), -35.0).front();
    const auto out = ducked (depth (24.0), test::constantLevel (2, static_cast<int> (key[0].size()), 0.0), &key);
    CHECK (-20.0 * std::log10 (static_cast<double> (out[0].back())) == Catch::Approx (12.0).margin (1.0e-3));
    CHECK (out[0] == out[1]);
}

TEST_CASE ("The ducking comes in at Duck Attack and goes at Duck Release")
{
    const double attackMs = GENERATE (5.0, 10.0, 40.0);
    const double releaseMs = GENERATE (100.0, 250.0);
    DuckerSettings settings = depth (20.0);
    settings.attackMs = attackMs;
    settings.releaseMs = releaseMs;
    settings.levelHoldMs = 0.0; // so Release starts with the key's last sample
    const auto key = keyThenSilence (-10.0, 1.0, 2.0);
    const auto reduction = reductionDb (settings, &key, static_cast<int> (key.front().size()));

    const auto in = test::crossings (reduction, 0.0, 20.0, 0);
    REQUIRE (in.sixtyThree);
    CHECK (*in.sixtyThree == Catch::Approx (attackMs * sampleRate / 1000.0).margin (2.0));

    const auto keyEnds = static_cast<std::size_t> (sampleRate);
    const auto out = test::crossings (reduction, 20.0, 0.0, keyEnds);
    REQUIRE (out.sixtyThree);
    CHECK (*out.sixtyThree == Catch::Approx (releaseMs * sampleRate / 1000.0).margin (2.0));
}

TEST_CASE ("The level hold keeps a low tone from rippling the ducking")
{
    // A 40 Hz tone whose peak sits midway between Duck Floor and Duck Full: held over 30 ms, a cycle and more, its level
    // is the peak throughout, so the ducking settles flat at half of Depth.
    const int length = samplesOf (1000.0);
    const Channels key { test::sine (40.0, -35.0, sampleRate, length) };
    DuckerSettings settings = depth (24.0);
    settings.levelHoldMs = 30.0;
    const auto reduction = [&]
    {
        auto wet = test::constantLevel (1, length, 0.0);
        Ducker ducker;
        ducker.prepare (sampleRate, 30.0);
        ducker.setSettings (settings, true);
        for (int start = 0; start < length; start += runSamples)
        {
            float* channels[] = { wet[0].data() + start };
            const float* keyChannels[] = { key[0].data() + start };
            const ConstAudioBlock piece { keyChannels, 1, runSamples };
            ducker.startRun();
            ducker.process ({ channels, 1, runSamples }, &piece);
        }
        std::vector<double> db;
        for (const float sample : wet[0])
            db.push_back (-20.0 * std::log10 (static_cast<double> (sample)));
        return db;
    }();
    const auto [low, high] = std::minmax_element (reduction.begin() + samplesOf (500.0), reduction.end());
    CHECK (*high - *low < 0.01);
    CHECK (*high == Catch::Approx (12.0).margin (0.05));
}

TEST_CASE ("At Depth 0 the Ducker leaves the wet signal bit for bit, whatever the key")
{
    const auto wet = test::noise (2, samplesOf (300.0));
    const auto key = test::noise (2, samplesOf (300.0), 7);
    CHECK (ducked (depth (0.0), wet, &key) == wet);
}

TEST_CASE ("Turning Depth down to 0 glides back to the wet signal, then leaves it bit for bit")
{
    const int length = samplesOf (600.0);
    const auto wet = test::noise (1, length);
    const auto key = test::steadyLevel (1, length, -10.0);
    const auto out = ducked (depth (24.0), wet, &key, samplesOf (200.0) / runSamples, depth (0.0));
    const auto settled = static_cast<std::ptrdiff_t> (samplesOf (400.0));
    CHECK (std::equal (out[0].begin() + settled, out[0].end(), wet[0].begin() + settled));
}

TEST_CASE ("The Ducker makes no click as the key comes and goes, or as Depth moves")
{
    const int length = samplesOf (1500.0);
    const Channels wet { test::sine (1000.0, -6.0, sampleRate, length) };
    // Bursts of a loud key, 150 ms on and 150 ms off.
    Channels key (1, std::vector<float> (static_cast<std::size_t> (length)));
    for (int i = 0; i < length; ++i)
        key[0][static_cast<std::size_t> (i)] = (i / samplesOf (150.0)) % 2 == 0 ? (i % 2 == 0 ? 0.5f : -0.5f) : 0.0f;
    const double attackMs = GENERATE (1.0, 10.0);
    DuckerSettings settings = depth (24.0);
    settings.attackMs = attackMs;
    CHECK (test::discontinuity (ducked (settings, wet, &key), 1000.0, sampleRate) < test::clickLimit);

    // Depth jumping from none to 40 dB and back under a steady loud key.
    const auto steady = test::steadyLevel (1, length, -6.0);
    DuckerSettings deep = depth (40.0);
    CHECK (test::discontinuity (ducked (depth (0.0), wet, &steady, samplesOf (300.0) / runSamples, deep), 1000.0, sampleRate) < test::clickLimit);
    CHECK (test::discontinuity (ducked (deep, wet, &steady, samplesOf (300.0) / runSamples, depth (0.0)), 1000.0, sampleRate) < test::clickLimit);
}

TEST_CASE ("The Ducker ducks the same whatever piece sizes a run is cut into")
{
    const int length = samplesOf (400.0);
    const auto wet = test::noise (2, length);
    const auto key = keyThenSilence (-25.0, 0.2, 0.2);
    const auto whole = ducked (depth (24.0), wet, &key);

    const int cut = GENERATE (1, 3, 7, 16);
    auto pieces = wet;
    Ducker ducker;
    ducker.prepare (sampleRate);
    ducker.setSettings (depth (24.0), true);
    for (int start = 0; start < length; start += runSamples)
    {
        ducker.startRun();
        for (int from = start; from < std::min (start + runSamples, length); from += cut)
        {
            const int size = std::min ({ cut, start + runSamples - from, length - from });
            float* channels[] = { pieces[0].data() + from, pieces[1].data() + from };
            const float* keyChannels[] = { key[0].data() + from };
            const ConstAudioBlock piece { keyChannels, 1, size };
            ducker.process ({ channels, 2, size }, &piece);
        }
    }
    CHECK (pieces == whole);
}

TEST_CASE ("The Ducker reports the Gain Reduction at the last sample, for a meter")
{
    const auto key = keyThenSilence (-10.0, 0.5);
    auto wet = test::constantLevel (1, static_cast<int> (key[0].size()), 0.0);
    Ducker ducker;
    ducker.prepare (sampleRate);
    ducker.setSettings (depth (12.0), true);
    CHECK (ducker.lastGainReductionDb() == 0.0);
    for (std::size_t start = 0; start < wet[0].size(); start += runSamples)
    {
        float* channels[] = { wet[0].data() + start };
        const float* keyChannels[] = { key[0].data() + start };
        const ConstAudioBlock piece { keyChannels, 1, runSamples };
        ducker.startRun();
        ducker.process ({ channels, 1, runSamples }, &piece);
    }
    CHECK (ducker.lastGainReductionDb() == Catch::Approx (-20.0 * std::log10 (static_cast<double> (wet[0].back()))).margin (1.0e-4));
    CHECK (ducker.lastGainReductionDb() == Catch::Approx (12.0).margin (1.0e-3));
}

TEST_CASE ("The Ducker never allocates once prepared, whatever it hears and however its settings move")
{
    const auto input = test::noise (2, runSamples);
    auto audio = input;
    const float* keyChannels[] = { input[0].data(), input[1].data() };
    const ConstAudioBlock key { keyChannels, 2, runSamples };
    Ducker ducker;
    ducker.prepare (sampleRate, 50.0);
    ducker.setSettings (depth (12.0), true);
    double noted = 0.0;

    test::AllocationGuard guard;
    for (int run = 0; run < 1024; ++run)
    {
        if (run % 128 == 0)
        {
            DuckerSettings settings = depth (run % 256 == 0 ? 24.0 : 0.0);
            settings.attackMs = run % 384 == 0 ? 1.0 : 10.0;
            settings.levelHoldMs = run % 512 == 0 ? 50.0 : 2.0;
            ducker.setSettings (settings, false);
        }
        audio = input;
        float* channels[] = { audio[0].data(), audio[1].data() };
        ducker.startRun();
        ducker.process ({ channels, 2, runSamples }, run % 3 == 0 ? nullptr : &key, [&] (double gain) { noted += gain; });
        noted += ducker.lastGainReductionDb();
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("The Ducker hands noteGain the gain at each sample it lowers, and only there")
{
    // One-sample pieces, so each call to noteGain belongs to one sample and its Gain Reduction.
    DuckerSettings settings = depth (12.0);
    settings.attackMs = 1.0;
    settings.releaseMs = 5.0;
    Ducker ducker;
    ducker.prepare (sampleRate);
    ducker.setSettings (settings, true);

    const auto loud = keyThenSilence (-10.0, 0.05, 0.25);
    Channels key { std::vector<float> (static_cast<std::size_t> (samplesOf (20.0)), 0.0f) };
    key[0].insert (key[0].end(), loud[0].begin(), loud[0].end());
    const int length = static_cast<int> (key[0].size());
    auto wet = test::constantLevel (2, length, 0.0);

    int twice = 0, wrongCall = 0, wrongGain = 0, wrongLeft = 0, hidden = 0;
    int firstCall = -1;
    bool lastCalled = false;
    for (int start = 0; start < length; start += runSamples)
    {
        ducker.startRun();
        for (int i = 0; i < runSamples; ++i)
        {
            const int index = start + i;
            float* channels[] = { wet[0].data() + index, wet[1].data() + index };
            const float* keyChannels[] = { key[0].data() + index };
            const ConstAudioBlock piece { keyChannels, 1, 1 };
            int calls = 0;
            double noted = 0.0;
            ducker.process ({ channels, 2, 1 }, &piece, [&] (double gain)
            {
                ++calls;
                noted = gain;
            });
            const double reduction = ducker.lastGainReductionDb();
            const float left = wet[0][static_cast<std::size_t> (index)];
            const float right = wet[1][static_cast<std::size_t> (index)];
            if (calls > 0)
            {
                if (firstCall < 0)
                    firstCall = index;
                if (calls > 1)
                    ++twice;
                if (noted != plugkit::decibelsToGain (-reduction) ||
                    left != static_cast<float> (noted) ||
                    right != static_cast<float> (noted))
                    ++wrongGain;
                if (left == 1.0f && right == 1.0f)
                    ++hidden;
            }
            else if (left != 1.0f || right != 1.0f)
                ++wrongLeft;
            if ((calls > 0) != (reduction > 0.0))
                ++wrongCall;
            lastCalled = calls > 0;
        }
    }

    CHECK (twice == 0);
    CHECK (wrongCall == 0);
    CHECK (wrongGain == 0);
    CHECK (wrongLeft == 0);
    CHECK (firstCall == samplesOf (20.0));
    REQUIRE (!lastCalled);
    CHECK (hidden > 0);
}
