#include "plugkit/NoiseProfileLearner.h"
#include "plugkit/SpectralDenoiseStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <vector>

namespace
{
using namespace plugkit::dynamics;
using State = NoiseProfileLearner::State;
using Error = NoiseProfileLearner::Error;
using Samples = std::vector<float>;

constexpr int length = 144000;

void feed (NoiseProfileLearner& learner, const Samples& left, const Samples* right = nullptr)
{
    const float* channels[] = { left.data(), right ? right->data() : nullptr };
    learner.consume ({ channels, right ? 2 : 1, static_cast<int> (left.size()) });
}

// Independent projection onto a single frequency, with no FFT or production window table.
double referenceDb (const Samples& input, int w, int k)
{
    std::vector<std::complex<double>> basis;
    for (int i = 0; i < w; ++i)
    {
        const double angle = 2.0 * std::numbers::pi * i / w;
        basis.push_back (std::polar (0.5 - 0.5 * std::cos (angle), -k * angle));
    }
    double power = 0.0;
    int frames = 0;
    for (int start = 0; start + w <= static_cast<int> (input.size()); start += w / 2)
    {
        std::complex<double> sum {};
        for (int i = 0; i < w; ++i)
            sum += static_cast<double> (input[start + i]) * basis[i];
        power += std::norm (sum);
        ++frames;
    }
    return 10.0 * std::log10 (std::max (1.0e-16, power / frames * 16.0 / (w * w)));
}

TEST_CASE ("Noise learner matches a direct DFT for DC, tone, Nyquist and changing noise power")
{
    for (int w : { 1024, 4096 })
    {
        NoiseProfileLearner learner;
        learner.prepare (48000, 1, w);
        for (auto seed : { 20261217u, 20261218u, 20261219u })
        {
            plugkit::test::Noise noise (seed);
            Samples input (length);
            for (int i = 0; i < length; ++i)
                input[i] = static_cast<float> (0.1 + (i % 2 ? -0.05 : 0.05)
                    + 0.2 * std::sin (std::numbers::pi * i / 4) + noise() * ((i / w) % 2 ? 0.001 : 0.15));

            learner.begin (seed, 123);
            feed (learner, input);
            REQUIRE (learner.readout().state == State::pending);
            const auto& p = *learner.pending();
            CHECK (p.frameCount == (w == 1024 ? 280 : 69));
            CHECK (p.captureSamples == length);
            CHECK (p.humFingerprint == 123);
            REQUIRE (p.bins().size() == static_cast<std::size_t> (w / 2 + 1));
            for (int k : { 0, 1, w / 8, w / 2 - 1, w / 2 })
            {
                const double expected = referenceDb (input, w, k);
                CAPTURE (w, seed, k, expected, p.bins()[k]);
                CHECK (std::abs (p.bins()[k] - expected) < 0.05);
            }
        }
    }
}

TEST_CASE ("Noise learner captures exactly three seconds across arbitrary host partitions")
{
    for (int rate : { 44100, 48000, 88200, 96000, 176400, 192000 })
    for (int w : { 1024, 4096 })
    {
        const int n = 3 * rate;
        auto data = plugkit::test::noise (1, n, 20261217);
        auto& input = data.front();
        NoiseProfileLearner mono, stereo;
        mono.prepare (rate, 1, w);
        mono.begin (1);
        feed (mono, input);
        REQUIRE (mono.pending());
        const auto expected = mono.pending()->bins();
        input.insert (input.begin(), 1.0f);
        input.resize (n + 8194, -1.0f);
        auto inverted = input;
        for (auto& x : inverted) x = -x;
        stereo.prepare (rate, 2, w);
        const float* pair[] = { input.data(), inverted.data() };
        stereo.consume ({ pair, 2, 1 });
        stereo.begin (1);
        stereo.consume ({ nullptr, 2, 0 });
        plugkit::test::Noise sizes (20261217);
        int offset = 0;
        const int blocks[] = { 1, 15, 16, 17, 63, 64, 127, 256, 511, 1024, 8193 };
        for (int j = 0; offset < n; ++j)
        {
            const float* channels[] = { input.data() + 1 + offset, inverted.data() + 1 + offset };
            const int count = j < 11 ? blocks[j] : 1 + static_cast<int> ((sizes() + 1.0f) * 4096);
            stereo.consume ({ channels, 2, count });
            offset += count;
            REQUIRE (stereo.readout().receivedSamples == std::min (offset, n));
        }
        REQUIRE (stereo.pending());
        CHECK (stereo.pending()->frameCount == 1 + (n - w) / (w / 2));
        const auto actual = stereo.pending()->bins();
        CHECK (std::equal (expected.begin(), expected.end(), actual.begin(), actual.end()));
    }
}

TEST_CASE ("Noise learner averages channel power and ignores an incomplete final frame")
{
    for (int w : { 1024, 4096 })
    {
        NoiseProfileLearner learner;
        learner.prepare (48000, 2, w);
        Samples left (length, 0.25f), right (length);
        left.back() = 0.99f;
        learner.begin (1);
        feed (learner, left, &right);
        REQUIRE (learner.pending());
        const auto bins = learner.pending()->bins();
        CHECK (std::abs (bins[0] - 10.0 * std::log10 (0.125)) < 0.001);
        CHECK (bins[10] == -160.0f);
    }
}

TEST_CASE ("Noise learner rejects invalid captures while keeping the accepted profile")
{
    NoiseProfileLearner learner;
    CHECK_FALSE (learner.prepare (48000, 3, 1024));
    CHECK_FALSE (learner.prepare (0, 1, 1024));
    CHECK_FALSE (learner.prepare (48000, 1, 1000));
    REQUIRE (learner.prepare (48000, 1, 1024));
    Samples input (length, 0.2f);
    learner.begin (1);
    feed (learner, input);
    REQUIRE (learner.accept (1));
    const float saved = learner.active()->bins()[0];
    int generation = 1;
    auto reject = [&] (float constant, float last, Error reason)
    {
        learner.begin (++generation);
        std::fill (input.begin(), input.end(), constant);
        input.back() = last;
        feed (learner, input);
        CHECK (learner.readout().state == State::failed);
        CHECK (learner.readout().error == reason);
        CHECK_FALSE (learner.pending());
        REQUIRE (learner.active());
        CHECK (learner.active()->bins()[0] == saved);
    };
    reject (0, 0, Error::silent);
    reject (1e-6f, 1e-6f, Error::silent);
    reject (0.2f, -1, Error::clipped);
    reject (0.2f, 1, Error::clipped);
    reject (0.2f, std::numeric_limits<float>::quiet_NaN(), Error::nonFinite);
    reject (0.2f, std::numeric_limits<float>::infinity(), Error::nonFinite);
    reject (0.6f, 0.6f, Error::overRange);
    learner.begin (++generation);
    learner.consume ({ nullptr, 1, 1 });
    CHECK (learner.readout().error == Error::missingInput);
    learner.begin (++generation);
    input.pop_back();
    feed (learner, input);
    learner.finish();
    CHECK (learner.readout().error == Error::incomplete);
    learner.begin (++generation);
    feed (learner, input);
    learner.cancel();
    CHECK (learner.readout().state == State::ready);
    CHECK (learner.active()->bins()[0] == saved);
}

TEST_CASE ("Noise learner supersedes, accepts and clears captures without audio thread allocation")
{
    NoiseProfileLearner learner;
    learner.prepare (48000, 2, 4096);
    Samples input (length, 0.1f);
    plugkit::test::AllocationGuard guard;
    learner.begin (1);
    feed (learner, input, &input);
    learner.begin (2);
    feed (learner, input, &input);
    const bool stale = learner.accept (1);
    const bool accepted = learner.accept (2);
    learner.begin (3);
    feed (learner, input, &input);
    learner.reset();
    const bool retained = learner.active() && ! learner.pending();
    learner.clear();
    const bool cleared = ! learner.active() && ! learner.accept (3);
    const auto allocations = guard.allocations();
    CHECK (allocations == 0);
    CHECK_FALSE (stale);
    CHECK (accepted);
    CHECK (retained);
    CHECK (cleared);
}

TEST_CASE ("Noise learner keeps the last accepted measurement until explicitly replaced")
{
    NoiseProfileLearner learner;
    learner.begin (1);
    CHECK (learner.readout().error == Error::invalidFormat);
    REQUIRE (learner.prepare (48000, 1, 4096));
    CHECK (learner.readout().requiredSamples == length);
    Samples loud (length, 0.25f), quiet (length, 0.125f);
    learner.begin (2);
    feed (learner, loud);
    REQUIRE (learner.accept (2));
    REQUIRE (learner.active());
    const float first = learner.active()->bins()[0];

    learner.begin (3);
    const float* channel[] = { loud.data() };
    learner.consume ({ channel, 1, length - 1 });
    CHECK (learner.readout().state == State::capturing);
    CHECK (learner.readout().receivedSamples == length - 1);
    CHECK (learner.readout().completedFrames == 69);
    CHECK_FALSE (learner.pending());
    learner.begin (4);
    CHECK (learner.readout().generation == 4);
    CHECK (learner.readout().receivedSamples == 0);
    feed (learner, quiet);
    CHECK_FALSE (learner.accept (3));
    CHECK (learner.active()->bins()[0] == first);
    REQUIRE (learner.accept (4));
    CHECK (std::abs (learner.active()->bins()[0] - first + 6.0206) < 0.001);

    learner.begin (5);
    feed (learner, loud);
    REQUIRE (learner.prepare (96000, 2, 1024));
    CHECK_FALSE (learner.accept (5));
    REQUIRE (learner.active());
    CHECK (learner.active()->sampleRate == 48000);
    CHECK (learner.active()->numChannels == 1);
    CHECK (learner.active()->windowSize == 4096);
    CHECK (learner.active()->hopSize == 2048);
    CHECK (learner.active()->version == 1);
    learner.begin (6);
    feed (learner, quiet);
    CHECK (learner.readout().error == Error::missingInput);
    learner.clear();
    CHECK (learner.readout().state == State::empty);
}

TEST_CASE ("Noise learner profiles attenuate the measured tone in the existing spectral denoiser")
{
    for (int w : { 1024, 4096 })
    {
        Samples samples (length);
        for (int i = 0; i < length; ++i)
            samples[i] = static_cast<float> (0.25 * std::sin (std::numbers::pi * i / 4));

        NoiseProfileLearner learner;
        REQUIRE (learner.prepare (48000, 1, w));
        learner.begin (1);
        feed (learner, samples);
        REQUIRE (learner.accept (1));
        const auto bins = learner.active()->bins();
        SpectralDenoiseSettings settings;
        settings.enabled = true;
        settings.windowSize = w;
        settings.hopSize = w / 2;
        settings.floorDb = 12.0;
        settings.profileDb.assign (bins.begin(), bins.end());

        // Configure once off the audio thread. Only the steady region has two full
        // analysis windows for every sample, with no startup transient.
        SpectralDenoiseStage stage;
        stage.prepare (48000, 1);
        stage.setSettings (settings);
        auto wet = samples;
        float* channel = wet.data();
        stage.process ({ &channel, 1, length });
        REQUIRE (stage.latencySamples() == w);
        double dryPower = 0.0, wetPower = 0.0;
        for (int i = 3 * w; i < length; ++i)
        {
            dryPower += samples[i - w] * samples[i - w];
            wetPower += wet[i] * wet[i];
        }
        const double reduction = 10.0 * std::log10 (dryPower / wetPower);
        CAPTURE (w, reduction);
        CHECK (std::abs (reduction - settings.floorDb) < 0.05);
    }
}
}
