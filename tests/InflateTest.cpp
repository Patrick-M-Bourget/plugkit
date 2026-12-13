// Inflate (plugkit/Inflate.h), new in plugkit for limiter1: Effect 0 passes the audio through bit for bit; the
// curve is odd, rising and never over full scale at every Curve; Curve moves the lift between the quiet parts and the
// parts near full scale; oversampled 4x, a 10 kHz tone's aliases stay under the 4x ceiling comp1's dyn-lab sets for
// Saturation; a change of Effect or Curve glides without a click; and nothing allocates.

#include "StageHarness.h"
#include "plugkit/Inflate.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <vector>

using namespace plugkit;
using saturation::Inflate;

TEST_CASE ("Inflate at Effect 0 passes every sample through bit for bit")
{
    Inflate inflate;
    inflate.set (0.0, GENERATE (-1.0, 0.0, 1.0), true);
    inflate.prepare (48000.0, 2);
    const auto input = test::noise (2, 4096, 5);
    auto output = stageHarness::toDouble (input);
    stageHarness::run (inflate, output);
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t i = 0; i < input[ch].size(); ++i)
            REQUIRE (output[ch][i] == static_cast<double> (input[ch][i]));
    CHECK (inflate.isPassingThrough());
}

TEST_CASE ("Inflate's curve is odd, rising, the line at and over full scale, and never over full scale under it")
{
    const double curve = GENERATE (-1.0, -0.5, 0.0, 0.5, 1.0);
    const double effect = GENERATE (0.25, 1.0);
    CAPTURE (curve, effect);
    double last = -2.0;
    for (int i = -20000; i <= 20000; ++i)
    {
        const double s = i / 10000.0;
        const double y = Inflate::transfer (s, effect, curve);
        REQUIRE (y >= last);
        REQUIRE (Inflate::transfer (-s, effect, curve) == -y);
        if (std::abs (s) >= 1.0)
            REQUIRE (y == s);
        else
            REQUIRE (std::abs (y) <= 1.0);
        last = y;
    }
}

TEST_CASE ("Curve moves Inflate's lift between the quiet parts and the parts near full scale")
{
    const auto liftDb = [] (double levelDb, double curve) {
        const double s = std::pow (10.0, levelDb / 20.0);
        return 20.0 * std::log10 (Inflate::transfer (s, 1.0, curve) / s);
    };
    // At -50 the quiet parts rise most; at +50 they barely move and the loud parts rise.
    CHECK (liftDb (-20.0, -1.0) > 4.0);
    CHECK (liftDb (-20.0, 1.0) < 0.5);
    CHECK (liftDb (-4.0, 1.0) > 1.0);
    CHECK (liftDb (-20.0, -1.0) > liftDb (-20.0, 0.0));
    CHECK (liftDb (-20.0, 0.0) > liftDb (-20.0, 1.0));
    // Half the Effect, about half the lift.
    CHECK (std::abs (liftDb (-20.0, 0.0) / 2.0 - 20.0 * std::log10 (Inflate::transfer (0.1, 0.5, 0.0) / 0.1)) < 0.1);
}

TEST_CASE ("Inflate oversampled 4x keeps a 10 kHz tone's aliases under the 4x ceiling")
{
    const double sampleRate = GENERATE (44100.0, 48000.0);
    const double curve = GENERATE (-1.0, 0.0, 1.0);
    CAPTURE (sampleRate, curve);
    Inflate inflate;
    inflate.set (1.0, curve, true);
    const double worst = stageHarness::worstAliasAt4x (inflate, sampleRate, 10000.0, -0.5);
    CHECK (worst < stageHarness::aliasCeilingAt4xDb);
}

TEST_CASE ("A change of Effect or Curve glides, with no click; a snapped one would click")
{
    const double sampleRate = 48000.0;
    const auto tone = test::stereo (test::sine (100.0, -3.0, sampleRate, 24000));
    const auto played = [&] (double effect, double curve, auto change) {
        Inflate inflate;
        inflate.set (effect, curve, true);
        inflate.prepare (sampleRate, 2);
        auto audio = stageHarness::toDouble (tone);
        stageHarness::run (inflate, audio, 256, [&] (int block) {
            if (block == 40)
                change (inflate);
        });
        return stageHarness::toFloat (audio);
    };
    const auto unchanged = [] (Inflate&) {};
    // What the test measures with no change at all, at either end: the tone's own shape through each setting.
    const double inherent = std::max (test::discontinuity (played (0.0, -1.0, unchanged), 100.0, sampleRate),
                                      test::discontinuity (played (1.0, 1.0, unchanged), 100.0, sampleRate));
    const auto glided = played (0.0, -1.0, [] (Inflate& i) { i.set (1.0, 1.0, false); });
    CHECK (test::discontinuity (glided, 100.0, sampleRate) < inherent * 1.05);
    // Snapped at the same point, the step is a click: the test can see one.
    const auto snapped = played (0.0, -1.0, [] (Inflate& i) { i.set (1.0, 1.0, true); });
    CHECK (test::discontinuity (snapped, 100.0, sampleRate) > inherent * 2.0);
}

TEST_CASE ("Inflate allocates nothing as it plays and its settings move")
{
    Inflate inflate;
    inflate.prepare (192000.0, 2);
    auto audio = stageHarness::toDouble (test::noise (2, 512, 2));
    double* channels[] { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    for (int block = 0; block < 200; ++block)
    {
        if (block % 20 == 0)
            inflate.set ((block % 40) / 40.0, block % 60 == 0 ? -1.0 : 0.5, false);
        inflate.process (channels, 2, 512);
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Inflate lifts by exactly 0.2 of full scale at each bump's peak at full Effect, and by no more anywhere")
{
    const double lo = 1.0 / std::sqrt (5.0);
    const double hi = std::sqrt (3.0 / 7.0);
    CHECK (std::abs (Inflate::transfer (lo, 1.0, -1.0) - lo - 0.2) < 1e-12);
    CHECK (std::abs (Inflate::transfer (hi, 1.0, 1.0) - hi - 0.2) < 1e-12);
    CHECK (std::abs (Inflate::transfer (lo, 0.5, -1.0) - lo - 0.1) < 1e-12);
    for (int i = 1; i < 10000; ++i)
    {
        const double s = i / 10000.0;
        REQUIRE (Inflate::transfer (s, 1.0, -1.0) - s <= 0.2 + 1e-12);
        REQUIRE (Inflate::transfer (s, 1.0, 1.0) - s <= 0.2 + 1e-12);
    }
}

TEST_CASE ("Inflate holds Effect to 0 to 1 and Curve to -1 to 1")
{
    const auto played = [] (double effect, double curve) {
        Inflate inflate;
        inflate.set (effect, curve, true);
        inflate.prepare (48000.0, 2);
        auto audio = stageHarness::toDouble (test::noise (2, 1024, 7));
        stageHarness::run (inflate, audio);
        return audio;
    };
    CHECK (played (1.5, 0.3) == played (1.0, 0.3));
    CHECK (played (0.7, 3.0) == played (0.7, 1.0));
    CHECK (played (0.7, -3.0) == played (0.7, -1.0));
    Inflate inflate;
    inflate.set (-0.5, 0.3, true);
    inflate.prepare (48000.0, 2);
    CHECK (inflate.isPassingThrough());
}
