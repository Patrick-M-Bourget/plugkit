// The detector, ported from comp1's tests/engine/StepResponseTest.cpp (comp1 at 754016a): dyn-lab's step responses for
// the Clean Character, read off the shared compressor model (DynamicsModel.h) in place of comp1's Engine. The rows for
// comp1's other Characters stay in comp1. New here: Hold, the step a fed-back detector brings, and allocations.

#include "DynamicsModel.h"

#include "plugkit/Detector.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace plugkit;
using dynamics::Detector;
using dynamics::Timing;

namespace
{

// A step response's times in ms, as dyn-lab's step prints them: Release counts from when it begins, after Hold.
struct Step
{
    double attack63, attack90, release63, release90, hold;
};

struct Rate
{
    double sampleRate;
    Step step;
};

struct Response
{
    std::string command; // the dyn-lab command that printed rates
    test::CompressorSettings settings;
    double gainReductionDb; // the Gain Reduction 20 dB over Threshold: (1 - 1/Ratio) 20 dB, capped at Range
    std::vector<Rate> rates;
};

// Each table is the output of the dyn-lab command named with it, copied as printed into comp1's test.
const std::vector<Response>& responses()
{
    static const std::vector<Response> all {
        { "python3 tools/dyn-lab/dynlab.py step --rates 44100 48000 88200 96000 176400 192000",
          {},
          15.0,
          { { 44100, { 10.0000, 23.0385, 100.0227, 230.2721, 0.0000 } },
            { 48000, { 10.0208, 23.0417, 100.0208, 230.2708, 0.0000 } },
            { 88200, { 10.0000, 23.0272, 100.0113, 230.2608, 0.0000 } },
            { 96000, { 10.0104, 23.0312, 100.0104, 230.2604, 0.0000 } },
            { 176400, { 10.0000, 23.0272, 100.0057, 230.2608, 0.0000 } },
            { 192000, { 10.0052, 23.0260, 100.0000, 230.2604, 0.0000 } } } },
        { "python3 tools/dyn-lab/dynlab.py step --attack 0.5 --release 50 --hold 20 --rates 44100 48000 88200 96000 176400 192000",
          { .attackMs = 0.5, .releaseMs = 50.0, .holdMs = 20.0 },
          15.0,
          { { 44100, { 0.5215, 1.1565, 50.0227, 115.1474, 20.0000 } },
            { 48000, { 0.5000, 1.1667, 50.0000, 115.1458, 20.0000 } },
            { 88200, { 0.5102, 1.1565, 50.0113, 115.1361, 20.0000 } },
            { 96000, { 0.5000, 1.1562, 50.0104, 115.1354, 20.0000 } },
            { 176400, { 0.5045, 1.1565, 50.0057, 115.1304, 20.0000 } },
            { 192000, { 0.5000, 1.1562, 50.0052, 115.1302, 20.0000 } } } },
        { "python3 tools/dyn-lab/dynlab.py step --range 6 --hold 20 --rates 48000",
          { .holdMs = 20.0, .rangeDb = 6.0 },
          6.0,
          { { 48000, { 10.0208, 23.0417, 100.0208, 230.2708, 20.0000 } } } },
    };
    return all;
}

constexpr double stepDb = 20.0;

// The Gain Reduction in dB on each sample of a steady level held for seconds, then of another for toSeconds, through
// one compressor: the first level settles it, the second is the step.
std::vector<double> gainReductionAfterStep (const test::CompressorSettings& settings, double sampleRate, double fromDb, double toDb, double seconds, double toSeconds)
{
    test::Compressor compressor (settings, sampleRate);
    compressor.process (test::steadyLevel (1, static_cast<int> (seconds * sampleRate), fromDb).front());
    return compressor.process (test::steadyLevel (1, static_cast<int> (toSeconds * sampleRate), toDb).front());
}

} // namespace

TEST_CASE ("Attack, Release and Hold match dyn-lab's step response within one sample, at every sample rate", "[sweep]")
{
    const auto& response = GENERATE (from_range (responses()));
    const auto& rate = GENERATE_REF (from_range (response.rates));
    CAPTURE (response.command, rate.sampleRate);
    const double sampleMs = 1000.0 / rate.sampleRate;
    const auto& settings = response.settings;
    const double quiet = settings.thresholdDb - stepDb, loud = settings.thresholdDb + stepDb;

    // Up from no Gain Reduction (the quiet level is below the Knee) to the full amount, for Attack.
    const auto attack = test::crossings (gainReductionAfterStep (settings, rate.sampleRate, quiet, loud, 1.0, 1.0), 0.0, response.gainReductionDb);
    REQUIRE (attack.ninety);
    CHECK (attack.held == 0);
    CHECK (std::abs (*attack.sixtyThree * sampleMs - rate.step.attack63) <= sampleMs);
    CHECK (std::abs (*attack.ninety * sampleMs - rate.step.attack90) <= sampleMs);

    // And back down, for Hold and Release: from a fresh compressor, loud for two seconds, then quiet for two.
    const auto release = test::crossings (gainReductionAfterStep (settings, rate.sampleRate, loud, quiet, 2.0, 2.0), response.gainReductionDb, 0.0);
    REQUIRE (release.ninety);
    CHECK (std::abs (release.held * sampleMs - rate.step.hold) <= sampleMs);
    CHECK (std::abs ((*release.sixtyThree - release.held) * sampleMs - rate.step.release63) <= sampleMs);
    CHECK (std::abs ((*release.ninety - release.held) * sampleMs - rate.step.release90) <= sampleMs);
}

TEST_CASE ("A pole covers 1 - 1/e of a step in its time, and Hold rounds to the nearest sample")
{
    for (const double sampleRate : { 44100.0, 48000.0, 192000.0 })
        for (const double ms : { 0.5, 10.0, 100.0, 5000.0 })
        {
            CAPTURE (sampleRate, ms);
            CHECK (std::abs (std::pow (dynamics::pole (ms, sampleRate), ms * sampleRate / 1000.0) - std::exp (-1.0)) <= 1.0e-9);
        }
    CHECK (dynamics::timing (10.0, 100.0, 20.0, 48000.0).holdSamples == 960);
    CHECK (dynamics::timing (10.0, 100.0, 20.0, 44100.0).holdSamples == 882);
    CHECK (dynamics::timing (10.0, 100.0, 0.01, 44100.0).holdSamples == 0);  // 0.441 samples
    CHECK (dynamics::timing (10.0, 100.0, 0.015, 44100.0).holdSamples == 1); // 0.6615
}

TEST_CASE ("Hold keeps the Gain Reduction where it stopped rising, and a rise restarts it")
{
    // An Attack that jumps straight to what is asked for and a Release that halves the way each sample, so every value
    // is exact.
    const Timing timing { .attackPole = 0.0, .releasePole = 0.5, .holdSamples = 5 };
    Detector detector;
    detector.prepare (48000.0);
    detector.startRun (100.0, false);
    CHECK (detector.process (10.0, timing) == 10.0);
    for (int i = 0; i < 3; ++i)
        CHECK (detector.process (0.0, timing) == 10.0);
    // A rise three samples into Hold: Attack takes it, and Hold starts again from there.
    CHECK (detector.process (12.0, timing) == 12.0);
    for (int i = 0; i < 5; ++i)
        CHECK (detector.process (0.0, timing) == 12.0);
    CHECK (detector.process (0.0, timing) == 6.0);
    CHECK (detector.process (0.0, timing) == 3.0);
    // Asking for less, but not nothing, releases toward that.
    CHECK (detector.process (1.0, timing) == 2.0);
    // A level held where the detector is is not a rise, so Hold doesn't start again: the next fall releases at once.
    CHECK (detector.process (2.0, timing) == 2.0);
    CHECK (detector.process (0.0, timing) == 1.0);

    detector.reset();
    CHECK (detector.process (0.0, timing) == 0.0);
}

TEST_CASE ("A detector's own step moves the Gain Reduction, with Attack's pole on a rise and Release's on a fall, after Hold")
{
    const Timing timing { .attackPole = 0.25, .releasePole = 0.75, .holdSamples = 2 };
    Detector detector;
    detector.prepare (48000.0);
    detector.startRun (100.0, false);
    std::vector<double> poles;
    const auto step = [&poles] (double previousDb, double pole) {
        poles.push_back (pole);
        return previousDb + 1.0;
    };
    CHECK (detector.process (10.0, timing, step) == 1.0);
    CHECK (detector.process (10.0, timing, step) == 2.0);
    // Asking for no more than the detector gives holds for two samples without stepping, then steps with Release's pole.
    CHECK (detector.process (0.0, timing, step) == 2.0);
    CHECK (detector.process (0.0, timing, step) == 2.0);
    CHECK (detector.process (0.0, timing, step) == 3.0);
    CHECK (poles == std::vector<double> { 0.25, 0.25, 0.75 });
}

TEST_CASE ("The detector allocates nothing as it runs")
{
    Detector detector;
    detector.prepare (48000.0);
    const auto timing = dynamics::timing (1.0, 50.0, 5.0, 48000.0);
    const auto noise = test::noise (1, 4800).front();

    test::AllocationGuard guard;
    double sum = 0.0;
    for (std::size_t i = 0; i < noise.size(); ++i)
    {
        if (i % 16 == 0)
            detector.startRun (50.0, i >= 2400);
        sum += detector.process (std::abs (noise[i]) * 20.0, timing);
    }
    CHECK (guard.allocations() == 0);
    CHECK (std::isfinite (sum));
}
