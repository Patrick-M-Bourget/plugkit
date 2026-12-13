// The Output stage, ported from eq1's tests/engine/OutputTest.cpp (its Output Gain, Phase Invert, Output Pan and Pan
// Mode cases) and tests/engine/ClickFreeTest.cpp (its Output cases) (eq1 at 9f171ae), against plugkit's OutputStage
// alone rather than eq1's whole Engine; the identity, extra gain and allocation cases are new in plugkit.

#include "plugkit/OutputStage.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <vector>

using namespace plugkit;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int length = 4096;

// Two channels of different noise, so the signal has both Mid and Side.
test::Channels stereoNoise() { return test::noise (2, length, 11); }

// What a stage prepared for the signal's channels makes of it with settings and extraGainDb, set at once.
test::Channels processed (const OutputSettings& settings, test::Channels signal, double extraGainDb = 0.0)
{
    OutputStage stage;
    stage.prepare (sampleRate, static_cast<int> (signal.size()));
    stage.setSettings (settings, extraGainDb, true);
    std::vector<float*> channels;
    for (auto& channel : signal)
        channels.push_back (channel.data());
    stage.process ({ channels.data(), static_cast<int> (channels.size()), length });
    return signal;
}

// Checks output channel ch is left * l + right * r of the input, sample by sample.
void checkMix (const test::Channels& input, const test::Channels& output, std::size_t ch, double l, double r)
{
    CAPTURE (ch, l, r);
    for (std::size_t i = 0; i < input[0].size(); ++i)
    {
        const double right = input.size() > 1 ? input[1][i] : 0.0;
        REQUIRE_THAT (output[ch][i], WithinAbs (l * input[0][i] + r * right, 1.0e-6));
    }
}

OutputSettings output (const std::function<void (OutputSettings&)>& edit)
{
    OutputSettings settings;
    edit (settings);
    return settings;
}
} // namespace

TEST_CASE ("Output Gain sets the level of the whole output, from silence to +36 dB")
{
    const auto input = stereoNoise();
    for (double db : { -12.0, 0.0, 6.0, 36.0 })
    {
        const double gain = std::pow (10.0, db / 20.0);
        const auto out = processed (output ([&] (OutputSettings& s) { s.gainDb = db; }), input);
        checkMix (input, out, 0, gain, 0.0);
        checkMix (input, out, 1, 0.0, gain);
    }
    const auto silent = processed (output ([] (OutputSettings& s) { s.gainDb = -std::numeric_limits<double>::infinity(); }), input);
    checkMix (input, silent, 0, 0.0, 0.0);
    checkMix (input, silent, 1, 0.0, 0.0);
}

TEST_CASE ("The extra gain, a plugin's Auto Gain, adds to Output Gain")
{
    const auto input = stereoNoise();
    const auto out = processed (output ([] (OutputSettings& s) { s.gainDb = -3.0; }), input, 9.0);
    const double gain = std::pow (10.0, 6.0 / 20.0);
    checkMix (input, out, 0, gain, 0.0);
    checkMix (input, out, 1, 0.0, gain);
}

TEST_CASE ("Phase Invert flips the polarity of every channel")
{
    const auto input = stereoNoise();
    const auto out = processed (output ([] (OutputSettings& s) { s.phaseInvert = true; }), input);
    checkMix (input, out, 0, -1.0, 0.0);
    checkMix (input, out, 1, 0.0, -1.0);

    const test::Channels mono { input[0] };
    checkMix (mono, processed (output ([] (OutputSettings& s) { s.phaseInvert = true; }), mono), 0, -1.0, 0.0);
}

TEST_CASE ("L/R Pan balances Left against Right: the centre leaves both alone, the other side turns down")
{
    const auto input = stereoNoise();
    const auto panned = [&] (double pan) { return processed (output ([=] (OutputSettings& s) { s.pan = pan; }), input); };

    auto out = panned (0.0);
    checkMix (input, out, 0, 1.0, 0.0);
    checkMix (input, out, 1, 0.0, 1.0);
    out = panned (-0.5);
    checkMix (input, out, 0, 1.0, 0.0);
    checkMix (input, out, 1, 0.0, 0.5);
    out = panned (1.0);
    checkMix (input, out, 0, 0.0, 0.0);
    checkMix (input, out, 1, 0.0, 1.0);
}

TEST_CASE ("M/S Pan Mode balances Mid against Side: left keeps the Mid, right the Side")
{
    const auto input = stereoNoise();
    const auto panned = [&] (double pan) {
        return processed (output ([=] (OutputSettings& s) {
                              s.panMode = PanMode::MidSide;
                              s.pan = pan;
                          }),
                          input);
    };

    auto out = panned (0.0);
    checkMix (input, out, 0, 1.0, 0.0);
    checkMix (input, out, 1, 0.0, 1.0);
    // All Mid: both channels carry (L + R) / 2.
    out = panned (-1.0);
    checkMix (input, out, 0, 0.5, 0.5);
    checkMix (input, out, 1, 0.5, 0.5);
    // All Side: left carries (L - R) / 2, right its opposite.
    out = panned (1.0);
    checkMix (input, out, 0, 0.5, -0.5);
    checkMix (input, out, 1, -0.5, 0.5);
    // Mid at half: L = M / 2 + S, R = M / 2 - S.
    out = panned (0.5);
    checkMix (input, out, 0, 0.75, -0.25);
    checkMix (input, out, 1, -0.25, 0.75);
}

TEST_CASE ("On a mono track, Pan and Pan Mode have no effect, and Output Gain still applies")
{
    const test::Channels mono { stereoNoise()[0] };
    for (auto mode : { PanMode::LeftRight, PanMode::MidSide })
        for (double pan : { -1.0, 0.5, 1.0 })
        {
            CAPTURE (static_cast<int> (mode), pan);
            checkMix (mono, processed (output ([=] (OutputSettings& s) {
                                           s.panMode = mode;
                                           s.pan = pan;
                                       }),
                                       mono),
                      0, 1.0, 0.0);
            checkMix (mono, processed (output ([=] (OutputSettings& s) {
                                           s.panMode = mode;
                                           s.pan = pan;
                                           s.gainDb = -6.0;
                                       }),
                                       mono),
                      0, std::pow (10.0, -6.0 / 20.0), 0.0);
        }
}

TEST_CASE ("A stage prepared for stereo takes a piece of one channel as mono: the gain alone")
{
    const test::Channels mono { stereoNoise()[0] };
    auto signal = mono;
    OutputStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings ({ .gainDb = 6.0, .pan = 1.0, .panMode = PanMode::LeftRight, .phaseInvert = true }, 0.0, true);
    float* channels[] = { signal[0].data() };
    stage.process ({ channels, 1, length });
    checkMix (mono, signal, 0, -std::pow (10.0, 6.0 / 20.0), 0.0);
}

TEST_CASE ("Output stage edges: Output Pan past its ends acts as its end, in either Pan Mode")
{
    const auto input = stereoNoise();
    for (auto mode : { PanMode::LeftRight, PanMode::MidSide })
    {
        CAPTURE (static_cast<int> (mode));
        const auto panned = [=] (double pan) {
            return processed (output ([=] (OutputSettings& s) {
                                  s.gainDb = -6.0;
                                  s.panMode = mode;
                                  s.pan = pan;
                              }),
                              input);
        };
        CHECK (panned (2.0) == panned (1.0));
        CHECK (panned (-3.0) == panned (-1.0));
    }
    // Equal to the end of the range, not silent: L/R at pan 2.0 leaves the Left channel silent.
    const auto out = processed (output ([] (OutputSettings& s) { s.gainDb = -6.0; s.pan = 2.0; }), input);
    checkMix (input, out, 0, 0.0, 0.0);
}

TEST_CASE ("Output stage edges: a stage prepared for mono gives every channel of a two-channel piece the gain alone")
{
    const auto input = stereoNoise();
    auto signal = input;
    OutputStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings ({ .gainDb = -6.0, .pan = 1.0, .panMode = PanMode::LeftRight, .phaseInvert = true }, 0.0, true);
    float* channels[] = { signal[0].data(), signal[1].data() };
    stage.process ({ channels, 2, length });
    const double g = std::pow (10.0, -6.0 / 20.0);
    checkMix (input, signal, 0, -g, 0.0);
    checkMix (input, signal, 1, 0.0, -g);
}

TEST_CASE ("At its default settings the Output stage leaves the audio untouched, bit for bit, stereo or mono")
{
    const auto input = stereoNoise();
    CHECK (processed ({}, input) == input);
    const test::Channels mono { input[0] };
    CHECK (processed ({}, mono) == mono);
    // And again once a change has glided back to the identity.
    OutputStage stage;
    stage.prepare (sampleRate, 2);
    stage.setSettings ({ .gainDb = -6.0, .pan = 0.3 }, 0.0, true);
    stage.setSettings ({}, 0.0, false);
    auto signal = input;
    float* channels[] = { signal[0].data(), signal[1].data() };
    for (int block = 0; block < 4 && ! stage.isAtIdentity(); ++block)
        stage.process ({ channels, 2, length });
    REQUIRE (stage.isAtIdentity());
    signal = input;
    stage.process ({ channels, 2, length });
    CHECK (signal == input);
}

namespace
{
constexpr double toneFrequency = 200.0;

// Plays a tone, at different levels and phases on the left and right so it has both Mid and Side, through a stage in
// blocks of blockSize (the last one shorter) for 2 s, with change (seconds, settings) editing the settings before each block.
test::Channels playTone (int numChannels, int blockSize, const std::function<void (double, OutputSettings&)>& change)
{
    const int total = static_cast<int> (2.0 * sampleRate);
    test::Channels signal { test::sine (toneFrequency, -12.0, sampleRate, total) };
    if (numChannels > 1)
        signal.push_back (test::sine (toneFrequency, -18.0, sampleRate, total, 1.0));
    OutputStage stage;
    stage.prepare (sampleRate, numChannels);
    OutputSettings settings;
    for (int start = 0; start < total; start += blockSize)
    {
        change (start / sampleRate, settings);
        stage.setSettings (settings, 0.0, false);
        std::vector<float*> channels;
        for (auto& channel : signal)
            channels.push_back (channel.data() + start);
        stage.process ({ channels.data(), numChannels, std::min (blockSize, total - start) });
    }
    return signal;
}

// On for a tenth of a second, off for the next.
bool alternating (double seconds) { return static_cast<int> (seconds * 10.0) % 2 == 1; }
} // namespace

TEST_CASE ("Jumps in Output Gain and switching Phase Invert do not click, nor does the extra gain")
{
    const int blockSize = GENERATE (16, 64, 512);
    const int control = GENERATE (0, 1);
    CAPTURE (blockSize, control);
    const auto played = playTone (2, blockSize, [control] (double seconds, OutputSettings& s) {
        const bool on = alternating (seconds);
        if (control == 0)
            s.gainDb = on ? 12.0 : -std::numeric_limits<double>::infinity();
        else
            s.phaseInvert = on;
    });
    CHECK (test::discontinuity (played, toneFrequency, sampleRate) < test::clickLimit);
}

TEST_CASE ("Jumps in Output Pan, and switching Pan Mode, do not click")
{
    const int blockSize = GENERATE (16, 64, 512);
    const bool switchMode = GENERATE (false, true);
    CAPTURE (blockSize, switchMode);
    const auto played = playTone (2, blockSize, [switchMode] (double seconds, OutputSettings& s) {
        const bool on = alternating (seconds);
        s.pan = switchMode ? 0.7 : on ? -1.0 : 1.0;
        s.panMode = switchMode && on ? PanMode::MidSide : PanMode::LeftRight;
    });
    CHECK (test::discontinuity (played, toneFrequency, sampleRate) < test::clickLimit);
}

TEST_CASE ("A change glides: the output leaves the old setting gradually, not in a jump")
{
    const auto played = playTone (1, 64, [] (double seconds, OutputSettings& s) { s.gainDb = seconds >= 1.0 ? -12.0 : 0.0; });
    const auto reference = test::sine (toneFrequency, -12.0, sampleRate, static_cast<int> (2.0 * sampleRate));
    const auto at = static_cast<std::size_t> (sampleRate);
    // A sample after the change, still close to the old level; 100 ms after, at the new one.
    CHECK_THAT (played[0][at + 1], WithinAbs (reference[at + 1], 1.0e-3));
    const auto later = at + static_cast<std::size_t> (0.1 * sampleRate);
    CHECK_THAT (played[0][later], WithinAbs (std::pow (10.0, -12.0 / 20.0) * reference[later], 1.0e-4));
}

TEST_CASE ("The Output stage allocates nothing as it processes or takes new settings")
{
    OutputStage stage;
    stage.prepare (sampleRate, 2);
    auto signal = stereoNoise();
    float* channels[] = { signal[0].data(), signal[1].data() };
    test::AllocationGuard guard;
    for (int block = 0; block < 32; ++block)
    {
        stage.setSettings ({ .gainDb = -3.0 * (block % 5), .pan = 0.1 * (block % 7), .panMode = block % 2 == 0 ? PanMode::LeftRight : PanMode::MidSide,
                             .phaseInvert = block % 3 == 0 },
                           0.5 * block, false);
        stage.process ({ channels, 2, 128 });
    }
    CHECK (guard.allocations() == 0);
}
