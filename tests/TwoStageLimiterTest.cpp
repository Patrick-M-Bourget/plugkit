// New in plugkit, for limiter1: the two-stage limiter. What limiter1's spec promises of its engine: the Ceiling
// is never passed (the sample peak with True Peak off, the true peak by a 16x reference with it on), the latency it
// reports is the one the audio has (and 0 with Lookahead 0, Oversampling Off and True Peak off), audio under the
// Ceiling with Inflate and Clip off comes out as it went in, Delta and the output add up to the input, Unity brings the
// output back to the input's loudness, the Output section plays before the catch so not even +36 dB of Output Gain
// passes the Ceiling, and it allocates nothing as it plays and its settings move.

#include "plugkit/Loudness.h"
#include "plugkit/TwoStageLimiter.h"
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
using plugkit::dynamics::LimiterStyle;
using plugkit::dynamics::TwoStageLimiter;
using plugkit::dynamics::TwoStageSettings;

namespace
{

// Loud material: pink noise with drum-like bursts on top, 6 s, stereo, the channels different.
test::Channels loudMaterial (double sampleRate, double levelDb = -20.0)
{
    const int length = static_cast<int> (6.0 * sampleRate);
    auto audio = test::pinkNoise (2, length, levelDb, 7);
    const int every = static_cast<int> (0.25 * sampleRate);
    for (int start = every / 3; start < length; start += every)
        for (int i = 0; i < static_cast<int> (0.02 * sampleRate) && start + i < length; ++i)
        {
            const double decay = std::exp (-i / (0.004 * sampleRate));
            const double hit = 0.7 * decay * std::sin (2.0 * 3.14159265358979 * 90.0 * i / sampleRate);
            audio[0][static_cast<std::size_t> (start + i)] += static_cast<float> (hit);
            audio[1][static_cast<std::size_t> (start + i)] += static_cast<float> (0.8 * hit);
        }
    return audio;
}

test::Channels limited (const test::Channels& input, double sampleRate, const TwoStageSettings& settings, const std::vector<int>& blocks = { 512 })
{
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, static_cast<int> (input.size()), 512, settings);
    auto audio = input;
    test::processInBlocks ([&] (float* const* channels, int numChannels, int numSamples) { limiter.process ({ channels, numChannels, numSamples }); },
                           audio, blocks);
    return audio;
}

test::Channels limitedWithOutput (const test::Channels& input, double sampleRate, const TwoStageSettings& settings, const OutputSettings& output)
{
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, static_cast<int> (input.size()), 512, settings);
    limiter.setOutput (output, 0.0, true);
    auto audio = input;
    test::processInBlocks ([&] (float* const* channels, int numChannels, int numSamples) { limiter.process ({ channels, numChannels, numSamples }); },
                           audio, { 512 });
    return audio;
}

TwoStageSettings loudSettings()
{
    TwoStageSettings s;
    s.gainDb = 12.0;
    s.ceilingDb = -1.0;
    return s;
}

double dbOf (double linear) { return 20.0 * std::log10 (linear); }

} // namespace

TEST_CASE ("The Ceiling is never passed: the sample peak with True Peak off, at every Oversampling and Lookahead")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const auto oversampling = GENERATE (Oversampling::x1, Oversampling::x2, Oversampling::x4, Oversampling::x8);
    const double lookaheadMs = GENERATE (0.0, 1.0, 5.0);
    const auto style = GENERATE (LimiterStyle::transparent, LimiterStyle::loud);
    CAPTURE (sampleRate, oversampling, lookaheadMs, style);
    auto settings = loudSettings();
    settings.truePeak = false;
    settings.oversampling = oversampling;
    settings.lookaheadMs = lookaheadMs;
    settings.style = style;
    const auto out = limited (loudMaterial (sampleRate), sampleRate, settings);
    CHECK (dbOf (test::samplePeak (out)) <= settings.ceilingDb + 1.0e-4);
}

TEST_CASE ("The true-peak catch holds stereo sign bursts against the independent 16x reference", "[true-peak]")
{
    const double rate = GENERATE (44100.0, 48000.0, 96000.0);
    auto settings = loudSettings();
    settings.oversampling = GENERATE (Oversampling::x1, Oversampling::x4);
    CAPTURE (rate, settings.oversampling);

    // Abrupt polarity reversals can put the highest peak between the detector's phases.
    // Silence around each burst leaves room for the path delay and the reference kernel.
    test::Channels audio (2, std::vector<float> (200 * 1024));
    unsigned state = 144u;
    for (std::size_t start = 128; start < audio.front().size(); start += 1024)
        for (std::size_t i = 0; i < 480; ++i)
            for (auto& channel : audio)
            {
                state = 1664525u * state + 1013904223u;
                channel[start + i] = (state >> 31) != 0u ? 0.98f : -0.98f;
            }

    const auto output = limited (audio, rate, settings);
    const double peakDb = dbOf (test::truePeak (output));
    CHECK (peakDb <= settings.ceilingDb + 0.05);
    CHECK (peakDb > settings.ceilingDb - 0.5);
}

TEST_CASE ("With True Peak on, the true peak stays at the Ceiling, by a 16x reference")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    const auto oversampling = GENERATE (Oversampling::x1, Oversampling::x4);
    const double lookaheadMs = GENERATE (0.0, 1.0);
    CAPTURE (sampleRate, oversampling, lookaheadMs);
    auto settings = loudSettings();
    settings.oversampling = oversampling;
    settings.lookaheadMs = lookaheadMs;
    const auto out = limited (loudMaterial (sampleRate), sampleRate, settings);
    CHECK (dbOf (test::truePeak (out)) <= settings.ceilingDb + 0.2);
}

TEST_CASE ("The latency reported is the audio's, and 0 with Lookahead 0, Oversampling Off and True Peak off")
{
    const double sampleRate = 48000.0;
    const auto oversampling = GENERATE (Oversampling::x1, Oversampling::x2, Oversampling::x8);
    const double lookaheadMs = GENERATE (0.0, 2.5);
    const bool truePeak = GENERATE (false, true);
    CAPTURE (oversampling, lookaheadMs, truePeak);
    TwoStageSettings settings;
    settings.oversampling = oversampling;
    settings.lookaheadMs = lookaheadMs;
    settings.truePeak = truePeak;
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 1, 512, settings);
    const int latency = limiter.latencySamples();
    CHECK (latency == TwoStageLimiter::latencySamples (sampleRate, oversampling, lookaheadMs, truePeak));
    if (oversampling == Oversampling::x1 && lookaheadMs == 0.0 && ! truePeak)
        CHECK (latency == 0);
    // A quiet impulse comes out latency samples later, at its height.
    test::Channels audio { test::impulse (4096, 100) };
    audio[0][100] = 0.25f;
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, audio, { 64 });
    const auto& out = audio[0];
    const auto loudest = std::max_element (out.begin(), out.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); });
    CHECK (std::distance (out.begin(), loudest) == 100 + latency);
    CHECK (std::abs (*loudest - 0.25f) < 0.01f);
}

TEST_CASE ("Under the Ceiling, with Inflate and Clip off, the output is the input, delayed, bit for bit")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    const auto oversampling = GENERATE (Oversampling::x1, Oversampling::x4);
    const double lookaheadMs = GENERATE (0.0, 1.0);
    const bool truePeak = GENERATE (false, true);
    CAPTURE (sampleRate, oversampling, lookaheadMs, truePeak);
    TwoStageSettings settings;
    settings.oversampling = oversampling;
    settings.lookaheadMs = lookaheadMs;
    settings.truePeak = truePeak;
    settings.ceilingDb = -1.0;
    const auto input = test::pinkNoise (2, static_cast<int> (sampleRate), -30.0, 3);
    const auto out = limited (input, sampleRate, settings, test::blockCuts()[4]);
    const int latency = TwoStageLimiter::latencySamples (sampleRate, oversampling, lookaheadMs, truePeak);
    const auto expected = test::delayed (input, latency);
    bool same = true;
    for (std::size_t ch = 0; ch < out.size(); ++ch)
        for (std::size_t i = 0; i < out[ch].size(); ++i)
            same = same && out[ch][i] == expected[ch][i];
    CHECK (same);
}

TEST_CASE ("The limiter's settings past their ends act as the ends, the Ceiling's included")
{
    const double sampleRate = 48000.0;
    const auto input = loudMaterial (sampleRate);

    auto sameOutput = [&] (const TwoStageSettings& first, const TwoStageSettings& second) {
        const auto out = limited (input, sampleRate, first);
        const auto expected = limited (input, sampleRate, second);
        bool same = true;
        for (std::size_t ch = 0; ch < out.size(); ++ch)
            for (std::size_t i = 0; i < out[ch].size(); ++i)
                same = same && out[ch][i] == expected[ch][i];
        CHECK (same);
    };

    SECTION ("Gain 30 vs 24")
    {
        auto past = loudSettings();
        past.gainDb = 30.0;
        auto at = loudSettings();
        at.gainDb = 24.0;
        sameOutput (past, at);
    }

    SECTION ("Ceiling -20 vs -12, Clip off")
    {
        auto past = loudSettings();
        past.ceilingDb = -20.0;
        auto at = loudSettings();
        at.ceilingDb = -12.0;
        sameOutput (past, at);
    }

    SECTION ("Ceiling -20 vs -12 with Clip on")
    {
        auto past = loudSettings();
        past.ceilingDb = -20.0;
        past.clipDb = 3.0;
        past.truePeak = false;
        auto at = loudSettings();
        at.ceilingDb = -12.0;
        at.clipDb = 3.0;
        at.truePeak = false;
        sameOutput (past, at);
    }

    SECTION ("Attack and Release past their ends")
    {
        auto pastAttack = loudSettings();
        pastAttack.attackMs = 20.0;
        auto atAttack = loudSettings();
        atAttack.attackMs = 10.0;
        sameOutput (pastAttack, atAttack);

        auto pastLow = loudSettings();
        pastLow.releaseMs = 0.5;
        auto atLow = loudSettings();
        atLow.releaseMs = 1.0;
        sameOutput (pastLow, atLow);

        auto pastHigh = loudSettings();
        pastHigh.releaseMs = 2000.0;
        auto atHigh = loudSettings();
        atHigh.releaseMs = 1000.0;
        sameOutput (pastHigh, atHigh);
    }

    SECTION ("Lookahead past its ends")
    {
        auto past = loudSettings();
        past.lookaheadMs = 8.0;
        auto at = loudSettings();
        at.lookaheadMs = 5.0;
        sameOutput (past, at);

        auto pastLow = loudSettings();
        pastLow.lookaheadMs = -1.0;
        auto atLow = loudSettings();
        atLow.lookaheadMs = 0.0;
        sameOutput (pastLow, atLow);
    }
}

TEST_CASE ("Block size makes no difference")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    const auto input = loudMaterial (sampleRate);
    const auto whole = limited (input, sampleRate, settings, { 512 });
    for (const auto& cuts : test::blockCuts())
    {
        const auto cut = limited (input, sampleRate, settings, cuts);
        CHECK (test::worstRelativeError (cut, whole) < 1.0e-6);
    }
}

TEST_CASE ("Delta and the output add up to the input after Gain, delayed")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.truePeak = GENERATE (false, true);
    const auto input = loudMaterial (sampleRate);
    const auto out = limited (input, sampleRate, settings);
    settings.delta = true;
    const auto delta = limited (input, sampleRate, settings);
    const int latency = TwoStageLimiter::latencySamples (sampleRate, settings.oversampling, settings.lookaheadMs, settings.truePeak);
    const auto expected = test::delayed (input, latency);
    double worst = 0.0;
    const double gain = test::gainOf (settings.gainDb);
    for (std::size_t ch = 0; ch < out.size(); ++ch)
        for (std::size_t i = 0; i < out[ch].size(); ++i)
            worst = std::max (worst, std::abs (static_cast<double> (out[ch][i]) + delta[ch][i] - gain * expected[ch][i]));
    CHECK (worst < 1.0e-5);
    // And Delta is what was taken away: something, and quieter than what went in.
    const double deltaDb = test::rmsDb (delta[0].data(), static_cast<int> (delta[0].size()));
    CHECK (deltaDb > -60.0);
    CHECK (deltaDb < test::rmsDb (input[0].data(), static_cast<int> (input[0].size())) + settings.gainDb);
}

TEST_CASE ("Unity brings the output back to the input's loudness")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.unity = true;
    const int length = static_cast<int> (20.0 * sampleRate);
    const auto input = test::pinkNoise (2, length, -20.0, 5);
    const auto out = limited (input, sampleRate, settings);
    const auto loudnessOf = [&] (const test::Channels& audio, int from) {
        loudness::Meter meter;
        meter.prepare (sampleRate, 2);
        const float* channels[] { audio[0].data() + from, audio[1].data() + from };
        meter.process (channels, 2, length - from);
        return meter.reading().integrated;
    };
    const int settled = static_cast<int> (10.0 * sampleRate);
    CHECK (std::abs (loudnessOf (out, settled) - loudnessOf (input, settled)) < 0.5);
    // Without Unity it is louder by most of the Gain.
    settings.unity = false;
    CHECK (loudnessOf (limited (input, sampleRate, settings), settled) > loudnessOf (input, settled) + 6.0);
}

TEST_CASE ("With the Output section before the catch, not even +36 dB of Output Gain passes the Ceiling")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    const double outputDb = GENERATE (6.0, 36.0);
    const bool truePeak = GENERATE (false, true);
    CAPTURE (sampleRate, outputDb, truePeak);
    auto settings = loudSettings();
    settings.truePeak = truePeak;
    OutputSettings output;
    output.gainDb = outputDb;
    output.pan = 0.5;
    output.panMode = PanMode::MidSide;
    output.phaseInvert = true;
    const auto out = limitedWithOutput (loudMaterial (sampleRate), sampleRate, settings, output);
    if (truePeak)
        CHECK (dbOf (test::truePeak (out)) <= settings.ceilingDb + 0.2);
    else
        CHECK (dbOf (test::samplePeak (out)) <= settings.ceilingDb + 1.0e-6);
}

TEST_CASE ("An Output Gain cut still turns the limited output down")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.truePeak = false;
    const auto input = loudMaterial (sampleRate);
    const auto full = limited (input, sampleRate, settings);
    OutputSettings output;
    output.gainDb = -6.0;
    const auto cut = limitedWithOutput (input, sampleRate, settings, output);
    double worst = 0.0;
    const double gain = test::gainOf (-6.0);
    for (std::size_t ch = 0; ch < full.size(); ++ch)
        for (std::size_t i = 0; i < full[ch].size(); ++i)
            worst = std::max (worst, std::abs (static_cast<double> (cut[ch][i]) - gain * full[ch][i]));
    CHECK (worst < 1.0e-5);
}

TEST_CASE ("At its identity the Output section changes nothing, bit for bit")
{
    const double sampleRate = 48000.0;
    const auto settings = loudSettings();
    const auto input = loudMaterial (sampleRate);
    CHECK (limitedWithOutput (input, sampleRate, settings, {}) == limited (input, sampleRate, settings));
}

TEST_CASE ("With an Output section, Delta and the output still add up, through it")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.truePeak = false;
    OutputSettings output;
    output.gainDb = 6.0;
    output.phaseInvert = true;
    const auto input = loudMaterial (sampleRate);
    const auto out = limitedWithOutput (input, sampleRate, settings, output);
    settings.delta = true;
    const auto delta = limitedWithOutput (input, sampleRate, settings, output);
    const int latency = TwoStageLimiter::latencySamples (sampleRate, settings.oversampling, settings.lookaheadMs, settings.truePeak);
    const auto expected = test::delayed (input, latency);
    const double gain = -test::gainOf (settings.gainDb + output.gainDb);
    double worst = 0.0;
    for (std::size_t ch = 0; ch < out.size(); ++ch)
        for (std::size_t i = 0; i < out[ch].size(); ++i)
            worst = std::max (worst, std::abs (static_cast<double> (out[ch][i]) + delta[ch][i] - gain * expected[ch][i]));
    CHECK (worst < 1.0e-4);
}

TEST_CASE ("Every Style holds the Ceiling, and the faster ones are louder")
{
    const double sampleRate = 48000.0;
    const auto input = loudMaterial (sampleRate);
    auto settings = loudSettings();
    settings.truePeak = false;
    double transparent = 0.0, loud = 0.0;
    for (const auto style : { LimiterStyle::transparent, LimiterStyle::punchy, LimiterStyle::dynamic, LimiterStyle::loud, LimiterStyle::safe })
    {
        CAPTURE (style);
        settings.style = style;
        settings.attackMs = dynamics::settingsOf (style).attackMs;
        settings.releaseMs = dynamics::settingsOf (style).releaseMs;
        const auto out = limited (input, sampleRate, settings);
        CHECK (dbOf (test::samplePeak (out)) <= settings.ceilingDb + 1.0e-4);
        const double rms = test::rmsDb (out[0].data(), static_cast<int> (out[0].size()));
        if (style == LimiterStyle::transparent)
            transparent = rms;
        if (style == LimiterStyle::loud)
            loud = rms;
    }
    CHECK (loud > transparent + 0.5);
}

TEST_CASE ("Independent limiter reductions follow their channel when the louder side changes")
{
    TwoStageSettings settings;
    settings.transientLink = 0.0;
    settings.releaseLink = 0.0;
    settings.gainDb = 12.0;
    auto input = test::noise (2, 8192, 17);
    for (std::size_t i = 0; i < input[0].size(); ++i)
        input[i < 4096 ? 0 : 1][i] *= 0.01f;

    const auto output = limited (input, 48000.0, settings);
    std::swap (input[0], input[1]);
    const auto reversed = limited (input, 48000.0, settings, { 37, 128 });
    CHECK (output[0] == reversed[1]);
    CHECK (output[1] == reversed[0]);
}

TEST_CASE ("The stages report their Gain Reduction")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = loudMaterial (sampleRate);
    TwoStageLimiter::Reduction most;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            limiter.process ({ c, n, s });
            const auto r = limiter.takeReduction();
            most.transientDb = std::max (most.transientDb, r.transientDb);
            most.releaseDb = std::max (most.releaseDb, r.releaseDb);
        },
        audio);
    CHECK (most.transientDb > 0.5);
    CHECK (most.releaseDb > 1.0);
    // Quiet, once released, exactly nothing.
    settings.gainDb = 0.0;
    settings.releaseMs = 10.0;
    settings.autoRelease = false;
    limiter.set (settings, true);
    auto quiet = test::pinkNoise (2, 48000, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, quiet);
    limiter.takeReduction();
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, quiet);
    const auto after = limiter.takeReduction();
    CHECK (after.transientDb == 0.0);
    CHECK (after.releaseDb == 0.0);
}

TEST_CASE ("The catch reports its Gain Reduction, and a take starts from nothing")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.oversampling = Oversampling::x1;
    settings.lookaheadMs = 0.0;
    settings.truePeak = true;
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = loudMaterial (sampleRate);
    double mostCatchDb = 0.0;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            limiter.process ({ c, n, s });
            const auto r = limiter.takeReduction();
            mostCatchDb = std::max (mostCatchDb, r.catchDb);
        },
        audio);
    INFO ("most catchDb = " << mostCatchDb);
    CHECK (mostCatchDb > 0.0);
    limiter.takeReduction();
    const auto second = limiter.takeReduction();
    CHECK (second.transientDb == 0.0);
    CHECK (second.releaseDb == 0.0);
    CHECK (second.catchDb == 0.0);
}

TEST_CASE ("Two-stage monitoring is on with Unity or Delta and through their glide back")
{
    const double sampleRate = 48000.0;
    TwoStageSettings settings;
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    // a. Nothing on: no monitoring.
    CHECK (! limiter.monitoring());
    // b. Unity on with snap: monitoring at once. Unity off with snap: off at once.
    settings.unity = true;
    limiter.set (settings, true);
    CHECK (limiter.monitoring());
    settings.unity = false;
    limiter.set (settings, true);
    CHECK (! limiter.monitoring());
    // c. Delta on with snap, then off without snap: on at once, and through the glide back.
    settings.delta = true;
    limiter.set (settings, true);
    CHECK (limiter.monitoring());
    settings.delta = false;
    limiter.set (settings, false);
    CHECK (limiter.monitoring());
    auto audio = test::pinkNoise (2, 64, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, audio);
    CHECK (limiter.monitoring());
    audio = test::pinkNoise (2, 24000, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, audio);
    CHECK (! limiter.monitoring());
    // d. The same as c for Unity.
    settings.unity = true;
    limiter.set (settings, true);
    CHECK (limiter.monitoring());
    settings.unity = false;
    limiter.set (settings, false);
    CHECK (limiter.monitoring());
    audio = test::pinkNoise (2, 64, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, audio);
    CHECK (limiter.monitoring());
    audio = test::pinkNoise (2, 24000, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, audio);
    CHECK (! limiter.monitoring());
}

TEST_CASE ("Two-stage monitoring left out of the output still moves its glides and Unity's offset")
{
    const double sampleRate = 48000.0;
    const auto input = loudMaterial (sampleRate);
    const auto reference = limited (input, sampleRate, loudSettings());
    // a. Delta on (from prepare): the output with monitoring off is the Delta-off output, bit for bit.
    auto deltaSettings = loudSettings();
    deltaSettings.delta = true;
    TwoStageLimiter deltaLimiter;
    deltaLimiter.prepare (sampleRate, 2, 512, deltaSettings);
    auto deltaAudio = input;
    test::processInBlocks ([&] (float* const* c, int n, int s) { deltaLimiter.process ({ c, n, s }, nullptr, false); }, deltaAudio);
    bool sameDelta = true;
    for (std::size_t ch = 0; ch < deltaAudio.size(); ++ch)
        for (std::size_t i = 0; i < deltaAudio[ch].size(); ++i)
            sameDelta = sameDelta && deltaAudio[ch][i] == reference[ch][i];
    CHECK (sameDelta);
    CHECK (deltaLimiter.monitoring());
    // b. The same with Unity on instead of Delta.
    auto unitySettings = loudSettings();
    unitySettings.unity = true;
    TwoStageLimiter unityLimiter;
    unityLimiter.prepare (sampleRate, 2, 512, unitySettings);
    auto unityAudio = input;
    test::processInBlocks ([&] (float* const* c, int n, int s) { unityLimiter.process ({ c, n, s }, nullptr, false); }, unityAudio);
    bool sameUnity = true;
    for (std::size_t ch = 0; ch < unityAudio.size(); ++ch)
        for (std::size_t i = 0; i < unityAudio[ch].size(); ++i)
            sameUnity = sameUnity && unityAudio[ch][i] == reference[ch][i];
    CHECK (sameUnity);
    CHECK (unityLimiter.monitoring());
    // c. Prepared with Delta on, then Delta off without snap: monitoring settles while the output stays dry.
    auto settleSettings = loudSettings();
    settleSettings.delta = true;
    TwoStageLimiter settleLimiter;
    settleLimiter.prepare (sampleRate, 2, 512, settleSettings);
    settleSettings.delta = false;
    settleLimiter.set (settleSettings, false);
    auto quietAudio = test::pinkNoise (2, 24000, -40.0, 1);
    test::processInBlocks ([&] (float* const* c, int n, int s) { settleLimiter.process ({ c, n, s }, nullptr, false); }, quietAudio);
    CHECK (! settleLimiter.monitoring());
    // d. Unity on: the same input, one limiter with monitoring allowed and one without.
    TwoStageLimiter trueLimiter, falseLimiter;
    trueLimiter.prepare (sampleRate, 2, 512, unitySettings);
    falseLimiter.prepare (sampleRate, 2, 512, unitySettings);
    auto trueAudio = input;
    auto falseAudio = input;
    std::vector<double> trueOffsets, falseOffsets;
    test::processInBlocks ([&] (float* const* c, int n, int s) {
        trueLimiter.process ({ c, n, s });
        trueOffsets.push_back (trueLimiter.unityOffsetDb());
    }, trueAudio);
    test::processInBlocks ([&] (float* const* c, int n, int s) {
        falseLimiter.process ({ c, n, s }, nullptr, false);
        falseOffsets.push_back (falseLimiter.unityOffsetDb());
    }, falseAudio);
    CHECK (trueOffsets.size() == falseOffsets.size());
    bool offsetsEqual = true;
    for (std::size_t i = 0; i < trueOffsets.size(); ++i)
        offsetsEqual = offsetsEqual && trueOffsets[i] == falseOffsets[i];
    CHECK (offsetsEqual);
    CHECK (trueOffsets.back() < -3.0);
}

TEST_CASE ("Two-stage total reduction lies between the largest stage and the sum of all three")
{
    const double sampleRate = 48000.0;
    const int setup = GENERATE (0, 1);
    CAPTURE (setup);
    auto settings = loudSettings();
    if (setup == 1)
    {
        settings.oversampling = Oversampling::x1;
        settings.lookaheadMs = 0.0;
        settings.truePeak = true;
    }
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = loudMaterial (sampleRate);
    double largest = 0.0;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            limiter.process ({ c, n, s });
            const auto r = limiter.takeReduction();
            CHECK (std::max (r.transientDb, std::max (r.releaseDb, r.catchDb)) <= r.totalDb + 1.0e-12);
            CHECK (r.totalDb <= r.transientDb + r.releaseDb + r.catchDb + 1.0e-12);
            largest = std::max (largest, r.totalDb);
        },
        audio);
    INFO ("largest totalDb = " << largest);
    CHECK (largest > 0.5);
    const auto afterRun = limiter.takeReduction();
    CHECK (afterRun.totalDb == 0.0);
    // Quiet, once released, exactly nothing.
    settings.gainDb = 0.0;
    settings.releaseMs = 10.0;
    settings.autoRelease = false;
    limiter.set (settings, true);
    auto quiet = test::pinkNoise (2, 48000, -40.0, 1);
    // The catch releases over 200 ms and only snaps to 0 under 1e-7 dB, so a 1 s quiet pass
    // leaves a sliver of catchDb behind; 7 s lets it reach exactly 0.
    for (int i = 0; i < 7; ++i)
        test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, quiet);
    limiter.takeReduction();
    test::processInBlocks ([&] (float* const* c, int n, int s) { limiter.process ({ c, n, s }); }, quiet);
    const auto after = limiter.takeReduction();
    CHECK (after.transientDb == 0.0);
    CHECK (after.releaseDb == 0.0);
    INFO ("after : catchDb = " << after.catchDb << " dB, totalDb = " << after.totalDb << " dB");
    CHECK (after.totalDb == 0.0);
}

TEST_CASE ("Unity's offset is never above 0, and moves with Unity off")
{
    const double sampleRate = 48000.0;
    // Unity off: the offset moves anyway, and stays at or under 0.
    auto settings = loudSettings();
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = loudMaterial (sampleRate);
    double largest = 0.0;
    double offset = 0.0;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            limiter.process ({ c, n, s });
            offset = limiter.unityOffsetDb();
            largest = std::max (largest, offset);
        },
        audio);
    INFO ("unity offset after the last block = " << offset);
    CHECK (largest <= 0.0);
    CHECK (offset < -3.0);
    // Gain 0, Ceiling -12: the limiter only takes level away, so the input is louder than the output and the offset stays 0.
    settings.gainDb = 0.0;
    settings.ceilingDb = -12.0;
    TwoStageLimiter limiter2;
    limiter2.prepare (sampleRate, 2, 512, settings);
    auto quiet = loudMaterial (sampleRate, -6.0);
    bool allZero = true;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            limiter2.process ({ c, n, s });
            allZero = allZero && limiter2.unityOffsetDb() == 0.0;
        },
        quiet);
    CHECK (allZero);
}

TEST_CASE ("Moving Gain and Ceiling doesn't click")
{
    const double sampleRate = 48000.0;
    auto settings = loudSettings();
    settings.gainDb = 0.0;
    settings.ceilingDb = 0.0;
    TwoStageLimiter limiter;
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = test::stereo (test::sine (100.0, -6.0, sampleRate, 48000));
    int block = 0;
    test::processInBlocks (
        [&] (float* const* c, int n, int s) {
            if (block == 30)
            {
                settings.gainDb = 9.0;
                settings.ceilingDb = -3.0;
                limiter.set (settings, false);
            }
            ++block;
            limiter.process ({ c, n, s });
        },
        audio, { 256 });
    CHECK (test::discontinuity (audio, 100.0, sampleRate, 4096) < test::clickLimit);
}

TEST_CASE ("The limiter allocates nothing as it plays and its settings, Oversampling and Lookahead included, change")
{
    const double sampleRate = 96000.0;
    TwoStageLimiter limiter;
    auto settings = loudSettings();
    limiter.prepare (sampleRate, 2, 512, settings);
    auto audio = loudMaterial (sampleRate);
    std::vector<float*> pointers (2);
    test::AllocationGuard guard;
    for (int block = 0; block < 400; ++block)
    {
        if (block % 50 == 0)
        {
            settings.oversampling = static_cast<Oversampling> ((block / 50) % 4);
            settings.lookaheadMs = (block / 50) % 3 * 2.0;
            settings.truePeak = (block / 100) % 2 == 0;
            settings.unity = ! settings.unity;
            settings.delta = block % 100 == 0;
            settings.clipDb = (block / 50) % 2 * 3.0;
            settings.inflateEffect = (block / 50) % 2 * 0.5;
            limiter.set (settings, false);
            limiter.setOutput ({ .gainDb = (block / 50) % 3 * 6.0, .pan = 0.25, .phaseInvert = block % 100 == 0 }, 1.0, false);
        }
        for (std::size_t ch = 0; ch < 2; ++ch)
            pointers[ch] = audio[ch].data() + static_cast<std::size_t> (block) * 512;
        limiter.process ({ pointers.data(), 2, 512 });
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("A silent channel cannot drain an absent channel's pending gain reduction")
{
    TwoStageSettings settings;
    settings.oversampling = Oversampling::x1;
    settings.truePeak = false;
    settings.lookaheadMs = 5.0;
    settings.transientLink = settings.releaseLink = 0.0;
    settings.autoRelease = false;
    settings.attackMs = 0.0;
    settings.releaseMs = 1.0;
    // Feed one hot right sample. Its gain must still arrive with that sample
    // even if the left channel runs alone for longer than the lookahead.
    const auto run = [&] (bool gap)
    {
        TwoStageLimiter limiter;
        limiter.prepare (48000.0, 2, 512, settings);
        test::Channels audio (2, std::vector<float> (512));
        float* channels[] { audio[0].data(), audio[1].data() };
        audio[1][0] = 2.0f;
        limiter.process ({ channels, 2, 1 });
        if (gap)
            limiter.process ({ channels, 1, 512 });
        std::fill (audio[1].begin(), audio[1].end(), 0.25f);
        limiter.process ({ channels, 2, 512 });
        return audio[1];
    };
    const auto uninterrupted = run (false);
    REQUIRE (uninterrupted[239] > 0.5f);
    CHECK (run (true) == uninterrupted);
}

TEST_CASE ("Linked stereo matches a duplicated channel through changes to either link")
{
    TwoStageSettings settings;
    settings.gainDb = 14.0;
    TwoStageLimiter stereo, reference;
    stereo.prepare (48000.0, 2, 512, settings);
    reference.prepare (48000.0, 3, 512, settings);

    for (int block = 0; block < 5; ++block)
    {
        settings.transientLink = block == 1 ? 0.0 : 1.0;
        settings.releaseLink = block == 3 ? 0.5 : 1.0;
        stereo.set (settings, false);
        reference.set (settings, false);
        auto audio = test::noise (2, 512, 73);
        for (float& x : audio[static_cast<std::size_t> (block % 2)])
            x *= 0.03f;
        auto expected = audio;
        auto duplicate = audio[0];
        float* two[] { audio[0].data(), audio[1].data() };
        float* three[] { expected[0].data(), expected[1].data(), duplicate.data() };
        stereo.process ({ two, 2, 512 });
        reference.process ({ three, 3, 512 });
        CHECK (audio == expected);
        const auto a = stereo.takeReduction();
        const auto b = reference.takeReduction();
        REQUIRE (a.totalDb > 0.0);
        CHECK (a.transientDb == b.transientDb);
        CHECK (a.releaseDb == b.releaseDb);
        CHECK (a.catchDb == b.catchDb);
        CHECK (a.totalDb == b.totalDb);
    }
}
