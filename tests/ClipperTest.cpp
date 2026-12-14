// The Clipper (plugkit/Clipper.h), new in plugkit for limiter1's Clip: off, and under its clip point, it passes
// the audio through bit for bit; above it, a peak comes out as Saturation's shape makes it, so the peaks into the
// limiter drop by what the shape gives; oversampled 4x, a 10 kHz tone's aliases stay under the 4x ceiling; turning it
// on or moving it glides without a click; and nothing allocates.

#include "StageHarness.h"
#include "plugkit/Clipper.h"
#include "plugkit/Saturation.h"
#include "plugkit/Units.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <vector>

using namespace plugkit;
using saturation::Clipper;

namespace
{
double peakOf (const stageHarness::Doubles& audio, std::size_t from = 0)
{
    double peak = 0.0;
    for (const auto& channel : audio)
        for (std::size_t i = from; i < channel.size(); ++i)
            peak = std::max (peak, std::abs (channel[i]));
    return peak;
}
} // namespace

TEST_CASE ("The Clipper off passes every sample through bit for bit, however loud")
{
    Clipper clipper;
    clipper.set (0.0, -1.0, true);
    clipper.prepare (48000.0, 2);
    auto input = test::noise (2, 4096, 9);
    for (auto& channel : input)
        for (auto& s : channel)
            s *= 4.0f;
    auto output = stageHarness::toDouble (input);
    stageHarness::run (clipper, output);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < input[ch].size(); ++i)
            REQUIRE (output[ch][i] == static_cast<double> (input[ch][i]));
}

TEST_CASE ("The Clipper on passes audio under its clip point through bit for bit")
{
    Clipper clipper;
    clipper.set (3.0, -1.0, true); // clip point -4 dBFS
    clipper.prepare (48000.0, 2);
    const auto input = test::stereo (test::sine (440.0, -4.5, 48000.0, 9600));
    auto output = stageHarness::toDouble (input);
    stageHarness::run (clipper, output);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < input[ch].size(); ++i)
            REQUIRE (output[ch][i] == static_cast<double> (input[ch][i]));
}

TEST_CASE ("Each Clip setting lowers a peak at the Ceiling by what Saturation's shape gives")
{
    const double clipDb = GENERATE (1.0, 2.0, 3.0, 4.5, 6.0);
    const double ceilingDb = -1.0;
    CAPTURE (clipDb);
    Clipper clipper;
    clipper.set (clipDb, ceilingDb, true);
    clipper.prepare (48000.0, 1);
    // A slow tone, so the ADAA's average along a step is the shape itself, peaking at the Ceiling.
    stageHarness::Doubles audio { std::vector<double> (48000) };
    const double ceiling = decibelsToGain (ceilingDb);
    for (std::size_t i = 0; i < audio[0].size(); ++i)
        audio[0][i] = ceiling * std::sin (2.0 * std::numbers::pi * 50.0 * static_cast<double> (i) / 48000.0);
    stageHarness::run (clipper, audio);
    const double point = decibelsToGain (ceilingDb - clipDb);
    const double expected = point * saturation::shape (ceiling / point);
    CHECK (std::abs (20.0 * std::log10 (peakOf (audio) / expected)) < 0.01);
    CHECK (peakOf (audio) < ceiling);
}

TEST_CASE ("The Clipper oversampled 4x keeps a 10 kHz tone's aliases under the 4x ceiling")
{
    const double sampleRate = GENERATE (44100.0, 48000.0);
    const double clipDb = GENERATE (1.0, 6.0);
    CAPTURE (sampleRate, clipDb);
    Clipper clipper;
    clipper.set (clipDb, 0.0, true);
    // The tone at the Ceiling, clipDb over the clip point.
    CHECK (stageHarness::worstAliasAt4x (clipper, sampleRate, 10000.0, 0.0) < stageHarness::aliasCeilingAt4xDb);
}

TEST_CASE ("Turning the Clipper on, moving it and turning it off glides with no click; snapping on would click")
{
    const double sampleRate = 48000.0;
    const auto tone = test::stereo (test::sine (100.0, 0.0, sampleRate, 24000));
    const auto played = [&] (auto change) {
        Clipper clipper;
        clipper.set (0.0, 0.0, true);
        clipper.prepare (sampleRate, 2);
        auto audio = stageHarness::toDouble (tone);
        stageHarness::run (clipper, audio, 256, [&] (int block) { change (clipper, block); });
        return stageHarness::toFloat (audio);
    };
    const double inherent = std::max (test::discontinuity (played ([] (Clipper&, int) {}), 100.0, sampleRate),
                                      test::discontinuity (played ([] (Clipper& c, int block) {
                                                               if (block == 0)
                                                                   c.set (6.0, 0.0, true);
                                                           }),
                                                           100.0, sampleRate));
    const auto glided = played ([] (Clipper& c, int block) {
        if (block == 20)
            c.set (6.0, 0.0, false);
        if (block == 40)
            c.set (2.0, -2.0, false);
        if (block == 60)
            c.set (0.0, -2.0, false);
    });
    CHECK (test::discontinuity (glided, 100.0, sampleRate) < inherent * 1.05);
    const auto snapped = played ([] (Clipper& c, int block) {
        if (block == 21)
            c.set (6.0, 0.0, true);
    });
    CHECK (test::discontinuity (snapped, 100.0, sampleRate) > inherent * 2.0);
}

TEST_CASE ("The Clipper fades out to a bit-exact pass-through once off")
{
    Clipper clipper;
    clipper.set (6.0, 0.0, true);
    clipper.prepare (48000.0, 1);
    clipper.set (0.0, 0.0, false);
    stageHarness::Doubles audio { std::vector<double> (48000, 0.0) };
    stageHarness::run (clipper, audio);
    CHECK (clipper.isPassingThrough());
    const auto input = test::noise (1, 1024, 4);
    auto output = stageHarness::toDouble (input);
    for (auto& s : output[0])
        s *= 3.0;
    const auto loud = output;
    stageHarness::run (clipper, output);
    CHECK (output == loud);
}

TEST_CASE ("The Clipper allocates nothing as it plays and its settings move")
{
    Clipper clipper;
    clipper.prepare (192000.0, 2);
    const auto input = stageHarness::toDouble (test::noise (2, 512, 2));
    auto audio = input;
    double* channels[] { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    for (int block = 0; block < 200; ++block)
    {
        if (block % 20 == 0)
            clipper.set ((block % 60) / 10.0, block % 40 == 0 ? -1.0 : -3.0, false);
        for (std::size_t ch = 0; ch < 2; ++ch)
            std::copy (input[ch].begin(), input[ch].end(), audio[ch].begin());
        clipper.process (channels, 2, 512);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("The Clipper holds Clip to 0 to 6 dB under the Ceiling")
{
    Clipper clipper;
    clipper.prepare (48000.0, 1);
    clipper.set (9.0, -1.0, true);
    CHECK (clipper.clipPoint() == decibelsToGain (-7.0));
    CHECK_FALSE (clipper.isPassingThrough());
    clipper.set (-2.0, -1.0, true);
    CHECK (clipper.clipPoint() == decibelsToGain (-1.0));
    CHECK (clipper.isPassingThrough());
}

TEST_CASE ("Turning the Clipper off keeps its clip point as it fades out; snapped off, the point moves to the Ceiling")
{
    Clipper clipper;
    clipper.prepare (48000.0, 1);
    clipper.set (3.0, -1.0, true);
    CHECK (clipper.clipPoint() == decibelsToGain (-4.0));
    clipper.set (0.0, -10.0, false);
    stageHarness::Doubles audio { std::vector<double> (48000, 0.0) };
    stageHarness::run (clipper, audio);
    CHECK (clipper.isPassingThrough());
    CHECK (clipper.clipPoint() == decibelsToGain (-4.0));
    clipper.set (0.0, -10.0, true);
    CHECK (clipper.clipPoint() == decibelsToGain (-10.0));
}
