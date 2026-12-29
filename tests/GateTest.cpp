// The Gate. dyn-lab's gate tables are ported from comp1's tests/engine/GateTest.cpp (comp1 at 754016a), read off the
// stage itself where comp1 played its Engine at Ratio 1:1, and so are comp1's tests of what it listens to; the rows
// that need comp1's Engine (Gate Position, the Dry path, latency) stay in comp1. New here: the level hold and the
// hysteresis as settings, LevelHold against a plain sliding maximum, switching on and off, Gate Ratio, Gate Knee, Gate
// Lookahead, Duck, the detection signal a plugin reads, and allocations.

#include "plugkit/Gate.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{

using test::Channels;

// The Gate on at gate's settings.
GateSettings on (GateSettings gate = {})
{
    gate.on = true;
    return gate;
}

// main (and the Sidechain, when given) through a Gate stage set to gate with source, in runs, from prepare() with the
// settings snapped: main gated, and the gain it applied at each sample (1 where it applied none).
struct Gated
{
    Channels audio;
    std::vector<double> gains;
};

Gated gated (const GateSettings& gate,
             double sampleRate,
             Channels main,
             const Channels* sidechain = nullptr,
             DetectionSource source = DetectionSource::Internal,
             const DetectionEq& eq = {},
             double maxLevelHoldMs = GateSettings {}.levelHoldMs,
             double lookaheadBudgetMs = 0.0)
{
    GateStage stage;
    stage.prepare (sampleRate, static_cast<int> (main.size()), maxLevelHoldMs, lookaheadBudgetMs);
    stage.setSettings (gate, source, eq, true);
    Gated out;
    const int length = static_cast<int> (main.front().size());
    for (int start = 0; start < length; start += runSamples)
    {
        const int size = std::min (runSamples, length - start);
        stage.startRun();
        std::vector<float*> channels;
        for (auto& channel : main)
            channels.push_back (channel.data() + start);
        std::vector<const float*> keyChannels;
        ConstAudioBlock key;
        if (sidechain != nullptr)
        {
            for (const auto& channel : *sidechain)
                keyChannels.push_back (channel.data() + start);
            key = { keyChannels.data(), static_cast<int> (keyChannels.size()), size };
        }
        const auto before = out.gains.size();
        out.gains.resize (before + static_cast<std::size_t> (size), 1.0);
        // The gain at each sample, read off the first channel: the tests' signals have no zero samples where it matters.
        const std::vector<float> first (channels.front(), channels.front() + size);
        stage.process ({ channels.data(), static_cast<int> (channels.size()), size }, sidechain != nullptr ? &key : nullptr);
        for (int i = 0; i < size; ++i)
            if (first[static_cast<std::size_t> (i)] != 0.0f)
                out.gains[before + static_cast<std::size_t> (i)] = static_cast<double> (channels.front()[i]) / first[static_cast<std::size_t> (i)];
    }
    out.audio = std::move (main);
    return out;
}

// The Gain Reduction in dB the Gate applied at each sample.
std::vector<double> reductionDb (const Gated& out)
{
    std::vector<double> reduction;
    for (const double gain : out.gains)
        reduction.push_back (-20.0 * std::log10 (gain));
    return reduction;
}

// A steady level of fromDb for fromSeconds, then toDb for toSeconds, through the Gate alone: the Gain Reduction in dB
// at each sample from the step on.
std::vector<double> reductionAfterStep (const GateSettings& gate, double sampleRate, double fromDb, double fromSeconds, double toDb, double toSeconds)
{
    auto input = test::steadyLevel (1, static_cast<int> (fromSeconds * sampleRate), fromDb);
    const auto after = test::steadyLevel (1, static_cast<int> (toSeconds * sampleRate), toDb);
    const auto from = static_cast<std::ptrdiff_t> (input.front().size());
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (on (gate), sampleRate, input));
    return { reduction.begin() + from, reduction.end() };
}

// A Gate step response's times in ms, as dyn-lab's gate prints them.
struct GateStep
{
    double releaseBegins, release63, release90, attack63, attack90;
};

struct GateRate
{
    double sampleRate;
    GateStep step;
};

struct GateResponse
{
    std::string command; // the dyn-lab command that printed rates
    GateSettings gate;
    std::vector<GateRate> rates;
};

// Each table is the output of the dyn-lab command named with it, copied as printed (comp1 at 754016a).
const std::vector<GateResponse>& gateResponses()
{
    static const std::vector<GateResponse> all {
        { "python3 tools/dyn-lab/dynlab.py gate --rates 44100 48000 88200 96000 176400 192000",
          {},
          { { 44100, { 30.0000, 100.0227, 230.2721, 1.0204, 2.3129 } },
            { 48000, { 30.0000, 100.0208, 230.2708, 1.0000, 2.3125 } },
            { 88200, { 30.0000, 100.0113, 230.2608, 1.0091, 2.3129 } },
            { 96000, { 30.0000, 100.0104, 230.2604, 1.0000, 2.3125 } },
            { 176400, { 30.0000, 100.0057, 230.2608, 1.0034, 2.3073 } },
            { 192000, { 30.0000, 100.0000, 230.2604, 1.0000, 2.3073 } } } },
        { "python3 tools/dyn-lab/dynlab.py gate --gate-attack 0.5 --gate-release 50 --gate-hold 0 --rates 44100 48000 88200 96000 176400 192000",
          { .attackMs = 0.5, .releaseMs = 50.0, .holdMs = 0.0 },
          { { 44100, { 10.0000, 50.0227, 115.1474, 0.5215, 1.1565 } },
            { 48000, { 10.0000, 50.0000, 115.1458, 0.5000, 1.1667 } },
            { 88200, { 10.0000, 50.0113, 115.1361, 0.5102, 1.1565 } },
            { 96000, { 10.0000, 50.0104, 115.1354, 0.5000, 1.1562 } },
            { 176400, { 10.0000, 50.0057, 115.1304, 0.5045, 1.1565 } },
            { 192000, { 10.0000, 50.0052, 115.1302, 0.5000, 1.1562 } } } },
    };
    return all;
}

constexpr double stepDb = 20.0;

// The level in dB of each channel of audio over its last samples, as a power.
std::vector<double> tailLevelsDb (const Channels& audio, std::size_t samples)
{
    std::vector<double> levels;
    for (const auto& channel : audio)
    {
        double power = 0.0;
        for (std::size_t i = channel.size() - samples; i < channel.size(); ++i)
            power += static_cast<double> (channel[i]) * channel[i];
        levels.push_back (10.0 * std::log10 (power / static_cast<double> (samples)));
    }
    return levels;
}

} // namespace

TEST_CASE ("Gate Attack, Gate Release and the delay before Gate Release begins match dyn-lab's gate within one sample, at every sample rate", "[sweep]")
{
    const auto& response = GENERATE (from_range (gateResponses()));
    const auto& rate = GENERATE_REF (from_range (response.rates));
    CAPTURE (response.command, rate.sampleRate);
    const double sampleMs = 1000.0 / rate.sampleRate;
    const auto& gate = response.gate;
    const double quiet = gate.thresholdDb - stepDb, loud = gate.thresholdDb + stepDb;

    // Closing, from open: when Gate Release begins, and its times from then.
    const double closingSeconds = (rate.step.releaseBegins + rate.step.release90) / 1000.0 + 0.01;
    const auto closing = test::crossings (reductionAfterStep (gate, rate.sampleRate, loud, 0.05, quiet, closingSeconds), 0.0, gate.rangeDb);
    REQUIRE (closing.ninety);
    CHECK (std::abs (closing.held * sampleMs - rate.step.releaseBegins) <= sampleMs);
    CHECK (std::abs ((*closing.sixtyThree - closing.held) * sampleMs - rate.step.release63) <= sampleMs);
    CHECK (std::abs ((*closing.ninety - closing.held) * sampleMs - rate.step.release90) <= sampleMs);

    // Opening, from closed and settled: 14 Gate Release time constants leave under 1e-5 of Gate Range to go.
    const double settleSeconds = (rate.step.releaseBegins + 14.0 * gate.releaseMs) / 1000.0;
    const auto opening = test::crossings (reductionAfterStep (gate, rate.sampleRate, quiet, settleSeconds, loud, 0.01), gate.rangeDb, 0.0);
    REQUIRE (opening.ninety);
    CHECK (std::abs (*opening.sixtyThree * sampleMs - rate.step.attack63) <= sampleMs);
    CHECK (std::abs (*opening.ninety * sampleMs - rate.step.attack90) <= sampleMs);
}

TEST_CASE ("Gate Release begins after Gate Hold and the level hold together, whatever the level hold is set to")
{
    const double sampleRate = 48000.0, sampleMs = 1000.0 / sampleRate;
    const double levelHoldMs = GENERATE (0.0, 2.5, 10.0, 25.0);
    const double holdMs = GENERATE (0.0, 20.0);
    CAPTURE (levelHoldMs, holdMs);
    const GateSettings gate { .holdMs = holdMs, .levelHoldMs = levelHoldMs };
    auto input = test::steadyLevel (1, 2400, gate.thresholdDb + stepDb);
    const auto after = test::steadyLevel (1, 24000, gate.thresholdDb - stepDb);
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (on (gate), sampleRate, input, nullptr, DetectionSource::Internal, {}, 25.0));
    const auto closing = test::crossings ({ reduction.begin() + 2400, reduction.end() }, 0.0, gate.rangeDb);
    REQUIRE (closing.ninety);
    CHECK (std::abs (closing.held * sampleMs - (holdMs + levelHoldMs)) <= sampleMs);
}

TEST_CASE ("The hysteresis sets how far under Gate Threshold the held level falls before an open Gate closes")
{
    const double sampleRate = 48000.0;
    const double hysteresisDb = GENERATE (0.0, 2.0, 6.0, 12.0);
    const double underDb = GENERATE (1.0, 4.0, 9.0);
    CAPTURE (hysteresisDb, underDb);
    const GateSettings gate { .hysteresisDb = hysteresisDb };
    // Open on a loud level, then underDb under Gate Threshold for 2 s, long past Gate Hold and Gate Release.
    auto input = test::steadyLevel (1, 4800, gate.thresholdDb + 10.0);
    const auto after = test::steadyLevel (1, 96000, gate.thresholdDb - underDb);
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (on (gate), sampleRate, input));
    const bool closes = underDb > hysteresisDb;
    CHECK (std::abs (reduction.back() - (closes ? gate.rangeDb : 0.0)) <= 1.0e-6);
}

TEST_CASE ("The level hold keeps a low tone over Gate Threshold from opening and closing the Gate every cycle")
{
    // A 50 Hz tone 10 dB over Gate Threshold, with Gate Hold 0 and a fast Gate Release: its samples near each zero
    // crossing fall far under it. Read from the tone's second cycle on, once the level hold has heard a peak.
    const double sampleRate = 48000.0;
    const GateSettings gate { .releaseMs = 1.0, .holdMs = 0.0 };
    const Channels tone { test::sine (50.0, gate.thresholdDb + 10.0, sampleRate, 48000) };
    const auto from = static_cast<std::ptrdiff_t> (0.02 * sampleRate);
    const auto held = reductionDb (gated (on (gate), sampleRate, tone));
    CHECK (*std::max_element (held.begin() + from, held.end()) < 1.0e-6);

    auto noLevelHold = gate;
    noLevelHold.levelHoldMs = 0.0;
    const auto chattering = reductionDb (gated (on (noLevelHold), sampleRate, tone));
    CHECK (*std::max_element (chattering.begin() + from, chattering.end()) > 1.0);
}

TEST_CASE ("The level hold is the most it was prepared for, at most")
{
    const double sampleRate = 48000.0, sampleMs = 1000.0 / sampleRate;
    const GateSettings gate { .holdMs = 0.0, .levelHoldMs = 40.0 };
    auto input = test::steadyLevel (1, 2400, gate.thresholdDb + stepDb);
    const auto after = test::steadyLevel (1, 24000, gate.thresholdDb - stepDb);
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (on (gate), sampleRate, input, nullptr, DetectionSource::Internal, {}, 15.0));
    const auto closing = test::crossings ({ reduction.begin() + 2400, reduction.end() }, 0.0, gate.rangeDb);
    CHECK (std::abs (closing.held * sampleMs - 15.0) <= sampleMs);
}

TEST_CASE ("With its Detection Level 20 dB under Gate Threshold the Gate lowers the input by Gate Range; above it, it passes bit for bit")
{
    const GateSettings gate {};
    const auto quiet = test::steadyLevel (2, 72000, gate.thresholdDb - stepDb);
    const auto loud = test::steadyLevel (2, 72000, gate.thresholdDb + stepDb);
    const auto quietDb = tailLevelsDb (quiet, 480), gatedDb = tailLevelsDb (gated (on (gate), 48000.0, quiet).audio, 480);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (gatedDb[ch] - (quietDb[ch] - gate.rangeDb)) <= 0.001);
    CHECK (gated (on (gate), 48000.0, loud).audio == loud);
}

TEST_CASE ("The expansion curve at hand-checked points: 2:1 and 4:1, a hard gate, 1:1, with and without a knee")
{
    const GateCurve twoToOne { .thresholdDb = -40.0, .inverseRatio = 0.5, .kneeDb = 0.0, .rangeDb = 30.0 };
    CHECK (expansion (-30.0, twoToOne) == 0.0);
    CHECK (expansion (-40.0, twoToOne) == 0.0);
    CHECK (std::abs (expansion (-50.0, twoToOne) - 10.0) <= 1.0e-12); // 1 dB more Gain Reduction for each dB under
    CHECK (expansion (-80.0, twoToOne) == 30.0);                      // capped at Gate Range
    CHECK (expansion (-std::numeric_limits<double>::infinity(), twoToOne) == 30.0);
    const GateCurve fourToOne { .thresholdDb = -40.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 30.0 };
    CHECK (std::abs (expansion (-45.0, fourToOne) - 15.0) <= 1.0e-12);

    // A 10 dB knee: none at its top, the quadratic across it, and the straight line from its bottom.
    auto knee = twoToOne;
    knee.kneeDb = 10.0;
    CHECK (expansion (-35.0, knee) == 0.0);
    CHECK (std::abs (expansion (-40.0, knee) - 1.25) <= 1.0e-12); // 1 * 5^2 / (2 * 10)
    CHECK (std::abs (expansion (-45.0, knee) - 5.0) <= 1.0e-12);
    CHECK (std::abs (expansion (-50.0, knee) - 10.0) <= 1.0e-12);

    // The hard gate: all of Gate Range under Gate Threshold; across a knee, the quadratic from none to all of it.
    const GateCurve hard { .thresholdDb = -40.0, .inverseRatio = 0.0, .kneeDb = 0.0, .rangeDb = 30.0 };
    CHECK (expansion (-40.0, hard) == 0.0);
    CHECK (expansion (-40.0001, hard) == 30.0);
    auto hardKnee = hard;
    hardKnee.kneeDb = 10.0;
    CHECK (expansion (-35.0, hardKnee) == 0.0);
    CHECK (std::abs (expansion (-40.0, hardKnee) - 7.5) <= 1.0e-12); // 30 * (5 / 10)^2
    CHECK (expansion (-45.0, hardKnee) == 30.0);

    const GateCurve unity { .thresholdDb = -40.0, .inverseRatio = 1.0, .kneeDb = 6.0, .rangeDb = 30.0 };
    CHECK (expansion (-60.0, unity) == 0.0);
    CHECK (expansion (-std::numeric_limits<double>::infinity(), unity) == 0.0);
}

TEST_CASE ("With a Gate Ratio, a closed Gate settles to the expansion curve's Gain Reduction at its Detection Level")
{
    const double sampleRate = 48000.0;
    const double inverseRatio = GENERATE (1.0 / 1.5, 0.5, 0.25);
    const double kneeDb = GENERATE (0.0, 12.0);
    const double underDb = GENERATE (8.0, 15.0, 40.0);
    CAPTURE (inverseRatio, kneeDb, underDb);
    const GateSettings gate { .rangeDb = 40.0, .inverseRatio = inverseRatio, .kneeDb = kneeDb };
    // Silence, then underDb under Gate Threshold for 2 s, long past Gate Attack.
    const auto reduction = reductionAfterStep (gate, sampleRate, -150.0, 0.1, gate.thresholdDb - underDb, 2.0);
    const GateCurve curve { gate.thresholdDb, inverseRatio, kneeDb, gate.rangeDb };
    CHECK (std::abs (reduction.back() - expansion (gate.thresholdDb - underDb, curve)) <= 0.01);
}

TEST_CASE ("With a Gate Ratio, an open Gate expands from the closing level, none while Gate Hold counts, then from Gate Threshold once closed")
{
    const double sampleRate = 48000.0;
    // 2:1, Gate Threshold -40 dB, the hysteresis 6 dB: open, the curve starts at -46 dB.
    const GateSettings gate { .rangeDb = 40.0, .inverseRatio = 0.5, .holdMs = 20.0 };
    // 4 dB under Gate Threshold, inside the hysteresis: it stays open, with no Gain Reduction.
    CHECK (std::abs (reductionAfterStep (gate, sampleRate, -20.0, 0.1, -44.0, 2.0).back()) <= 1.0e-6);
    // 8 dB under: past the closing level, so Gate Hold counts with none, then the Gate closes on Gate Threshold's curve.
    const auto reduction = reductionAfterStep (gate, sampleRate, -20.0, 0.1, -48.0, 2.0);
    const auto holdEnds = static_cast<std::size_t> ((gate.holdMs + gate.levelHoldMs) / 1000.0 * sampleRate) - 48;
    CHECK (*std::max_element (reduction.begin(), reduction.begin() + static_cast<std::ptrdiff_t> (holdEnds)) <= 1.0e-6);
    CHECK (std::abs (reduction.back() - 8.0) <= 0.01);
}

TEST_CASE ("At the default Gate Ratio and Gate Knee the Gate is the hard gate, bit for bit, whatever else is set")
{
    // Noise, 60 dB down after its first quarter, so the Gate opens on the first and closes on the rest.
    auto input = test::noise (2, 48000);
    for (auto& channel : input)
        for (std::size_t i = 12000; i < channel.size(); ++i)
            channel[i] *= 0.001f;
    const GateSettings hard { .thresholdDb = -20.0, .rangeDb = 30.0, .holdMs = 5.0 };
    auto explicitHard = hard;
    explicitHard.inverseRatio = 0.0;
    explicitHard.kneeDb = 0.0;
    const auto out = gated (on (hard), 48000.0, input);
    CHECK (out.audio == gated (on (explicitHard), 48000.0, input).audio);
    const auto reduction = reductionDb (out);
    CHECK (*std::max_element (reduction.begin(), reduction.begin() + 12000) == 0.0);
    const auto inputDb = tailLevelsDb (input, 4800), gatedDb = tailLevelsDb (out.audio, 4800);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (gatedDb[ch] - (inputDb[ch] - 30.0)) <= 0.1); // Gate Release all but done
}

TEST_CASE ("Gate Ratio and Gate Knee glide: a change moves the Gain Reduction smoothly to the new curve's")
{
    const double sampleRate = 48000.0;
    const GateSettings from { .rangeDb = 40.0, .inverseRatio = 0.5 }, to { .rangeDb = 40.0, .inverseRatio = 0.25, .kneeDb = 6.0 };
    const auto input = test::steadyLevel (1, 96000, from.thresholdDb - 10.0);
    GateStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (on (from), DetectionSource::Internal, {}, true);
    std::vector<double> reduction;
    auto audio = input;
    for (int start = 0; start < 96000; start += runSamples)
    {
        if (start == 48000)
            stage.setSettings (on (to), DetectionSource::Internal, {}, false);
        float* channels[] = { audio[0].data() + start };
        stage.startRun();
        double applied = 1.0;
        stage.process ({ channels, 1, runSamples }, nullptr, [&] (double gain) { applied = gain; });
        reduction.push_back (-20.0 * std::log10 (applied));
    }
    CHECK (std::abs (reduction[48000 / runSamples - 1] - 10.0) <= 0.01);
    CHECK (std::abs (reduction.back() - expansion (from.thresholdDb - 10.0, { from.thresholdDb, 0.25, 6.0, 40.0 })) <= 0.01);
    double largestStep = 0.0;
    for (std::size_t i = 1; i < reduction.size(); ++i)
        largestStep = std::max (largestStep, std::abs (reduction[i] - reduction[i - 1]));
    CHECK (largestStep < 1.0); // 20 dB over about 50 ms, in runs of a third of a ms
}

TEST_CASE ("With the Gate off, it changes nothing, bit for bit, whatever its settings")
{
    const auto input = test::noise (2, 4000);
    const GateSettings gate { .on = false, .thresholdDb = 0.0, .rangeDb = 60.0, .attackMs = 0.005, .releaseMs = 5.0, .holdMs = 0.0 };
    CHECK (gated (gate, 48000.0, input).audio == input);
}

TEST_CASE ("The Gate never listens to a feedback path: from silence, closed, a tone 1 dB over Gate Threshold opens it within Gate Attack's 90% time")
{
    // A feedback Gate would hear its own closed output, Gate Range under the input, and never open.
    const double sampleRate = 48000.0;
    const GateSettings gate { .releaseMs = 5.0, .holdMs = 0.0 };
    auto input = Channels (1, std::vector<float> (24000, 0.0f));
    const auto tone = test::steadyLevel (1, 480, gate.thresholdDb + 1.0);
    input.front().insert (input.front().end(), tone.front().begin(), tone.front().end());
    const auto reduction = reductionDb (gated (on (gate), sampleRate, input));
    const auto opening = test::crossings ({ reduction.begin() + 24000, reduction.end() }, gate.rangeDb, 0.0);
    REQUIRE (opening.ninety);
    CHECK (*opening.ninety * 1000.0 / sampleRate <= 2.3125 + 1000.0 / sampleRate);
}

TEST_CASE ("With External, the Sidechain opens and closes the Gate whatever the main's level")
{
    const GateSettings gate {};
    const auto loud = test::steadyLevel (2, 72000, gate.thresholdDb + stepDb);
    const auto quiet = test::steadyLevel (2, 72000, gate.thresholdDb - stepDb);
    // A quiet main, opened by a loud Sidechain: untouched.
    CHECK (gated (on (gate), 48000.0, quiet, &loud, DetectionSource::External).audio == quiet);
    // A loud main, closed by a quiet Sidechain: lowered by Gate Range.
    const auto closedDb = tailLevelsDb (gated (on (gate), 48000.0, loud, &quiet, DetectionSource::External).audio, 480);
    const auto loudDb = tailLevelsDb (loud, 480);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (closedDb[ch] - (loudDb[ch] - gate.rangeDb)) <= 0.001);
}

TEST_CASE ("With External and no Sidechain connected the Gate stays open; a connected silent Sidechain closes it by Gate Range")
{
    const GateSettings gate {};
    const auto quiet = test::steadyLevel (2, 72000, gate.thresholdDb - stepDb);
    CHECK (gated (on (gate), 48000.0, quiet, nullptr, DetectionSource::External).audio == quiet);
    const Channels silence (2, std::vector<float> (72000, 0.0f));
    const auto closedDb = tailLevelsDb (gated (on (gate), 48000.0, quiet, &silence, DetectionSource::External).audio, 480);
    const auto quietDb = tailLevelsDb (quiet, 480);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (closedDb[ch] - (quietDb[ch] - gate.rangeDb)) <= 0.001);
}

TEST_CASE ("On a stereo signal the Gate puts one gain on both channels, from the louder")
{
    const GateSettings gate {};
    // The left over Gate Threshold, the right far under it: both stay open, so the Gate changes nothing.
    const auto input = test::steadyLevels ({ gate.thresholdDb + 3.0, gate.thresholdDb - 40.0 }, 72000);
    CHECK (gated (on (gate), 48000.0, input).audio == input);
    // Both under it, one gain on each: the two keep their difference.
    const auto under = test::steadyLevels ({ gate.thresholdDb - 10.0, gate.thresholdDb - 30.0 }, 72000);
    const auto out = gated (on (gate), 48000.0, under).audio;
    for (std::size_t i = 0; i < under[0].size(); i += 997)
    {
        CAPTURE (i);
        CHECK (std::abs (out[0][i] / under[0][i] - out[1][i] / under[1][i]) <= 1.0e-6f);
    }
}

TEST_CASE ("The Gate listens after the Detection EQ: its high-pass closes the Gate on a low tone that would keep it open")
{
    // A -20 dB 50 Hz tone, 10 dB over Gate Threshold.
    const double sampleRate = 48000.0;
    const GateSettings gate { .thresholdDb = -30.0 };
    const Channels tone { test::sine (50.0, -20.0, sampleRate, 72000) };
    CHECK (gated (on (gate), sampleRate, tone).audio == tone);
    // The high-pass at 500 Hz, 48 dB/oct, takes the tone about 160 dB down in what the Gate hears.
    DetectionEq eq;
    eq.highPass.on = true;
    eq.highPass.filter.frequency = 500.0;
    eq.highPass.filter.slope = 48.0;
    const auto gatedDb = tailLevelsDb (gated (on (gate), sampleRate, tone, nullptr, DetectionSource::Internal, eq).audio, 4800);
    CHECK (std::abs (gatedDb[0] - (tailLevelsDb (tone, 4800)[0] - gate.rangeDb)) <= 0.001);
}

TEST_CASE ("Switching the Gate on or off glides its Gain Reduction in or out, and isOff() says when it is gone exactly")
{
    const double sampleRate = 48000.0;
    const GateSettings gate {};
    const int length = 168000; // 3.5 s
    auto input = test::steadyLevel (1, length, gate.thresholdDb - stepDb);
    GateStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (gate, DetectionSource::Internal, {}, true);
    CHECK (stage.isOff());

    std::vector<double> reduction;
    std::vector<bool> offAfter; // isOff() after each run
    for (int start = 0, run = 0; start < length; start += runSamples, ++run)
    {
        if (run == 6000) // 2 s in, its detector closed and settled all along: on
            stage.setOn (true);
        if (run == 9000) // 3 s in: off again
            stage.setOn (false);
        stage.startRun();
        std::vector<float> piece (input.front().begin() + start, input.front().begin() + start + runSamples);
        float* channels[] = { piece.data() };
        stage.process ({ channels, 1, runSamples }, nullptr);
        for (int i = 0; i < runSamples; ++i)
            reduction.push_back (-20.0 * std::log10 (static_cast<double> (piece[static_cast<std::size_t> (i)]) / input.front()[static_cast<std::size_t> (start + i)]));
        offAfter.push_back (stage.isOff());
    }
    // Off, nothing; switched on, it glides in from nothing over the glide time; then off, out, to nothing exactly.
    CHECK (std::all_of (reduction.begin(), reduction.begin() + 96000, [] (double db) { return db == 0.0; }));
    CHECK (reduction[96000] < 0.01 * gate.rangeDb);
    CHECK (reduction[96000 + 240] < 0.5 * gate.rangeDb);
    CHECK (std::abs (reduction[144000 - 1] - gate.rangeDb) <= 1.0e-6);
    for (std::size_t n = 96001; n < 144000; ++n)
        REQUIRE (reduction[n] >= reduction[n - 1]);
    CHECK (reduction.back() == 0.0);
    CHECK (stage.isOff());
    // Off only while it applies nothing: not while it glides in or out.
    for (std::size_t run = 0; run < offAfter.size(); ++run)
    {
        CAPTURE (run);
        const auto last = reduction.begin() + static_cast<std::ptrdiff_t> ((run + 1) * runSamples);
        if (run >= 6000 && run < 9000)
            REQUIRE_FALSE (offAfter[run]);
        if (offAfter[run])
            REQUIRE (*(last - 1) == 0.0);
    }
    CHECK_FALSE (offAfter[9000]);
}

TEST_CASE ("The Gate tracks the next quieter peak and silence as louder key samples expire")
{
    // A 2:1 expander with matching attack and release lets us follow the expected
    // reduction directly from the loudest sample in each 1 ms window.
    const GateSettings gate { .thresholdDb = -12.0, .rangeDb = 48.0, .inverseRatio = 0.5, .attackMs = 0.5,
                              .releaseMs = 0.5, .holdMs = 0.0, .levelHoldMs = 1.0, .hysteresisDb = 0.0 };
    Channels key (1, std::vector<float> (512));
    auto& samples = key.front();
    for (std::size_t i = 0; i < 320; ++i)
        samples[i] = (i % 83 == 0) ? -0.5f : 0.125f / static_cast<float> (i + 1);
    const auto out = gated (on (gate), 48000.0, test::steadyLevel (1, 512, 0.0), &key, DetectionSource::External);
    const double k = pole (gate.attackMs, 48000.0);
    double expectedDb = 0.0;
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        double loudestDb = -std::numeric_limits<double>::infinity();
        for (auto j = i - std::min<std::size_t> (i, 48); j <= i; ++j)
            loudestDb = std::max (loudestDb, gainToDecibels (std::abs (static_cast<double> (samples[j]))));
        const double target = std::clamp (gate.thresholdDb - loudestDb, 0.0, gate.rangeDb);
        expectedDb = k * expectedDb + (1.0 - k) * target;
        CAPTURE (i);
        REQUIRE (std::abs (out.gains[i] - decibelsToGain (-expectedDb)) < 1.0e-6);
    }
}

TEST_CASE ("LevelHold is the loudest level over the sample and the window before it, as the window changes")
{
    std::mt19937 random (7);
    std::uniform_real_distribution<double> level (-90.0, 0.0);
    std::uniform_int_distribution<int> window (0, 40);
    LevelHold hold;
    hold.prepare (40);
    std::vector<double> levels;
    int holdSamples = 40;
    for (int n = 0; n < 20000; ++n)
    {
        if (n % 500 == 0)
        {
            holdSamples = window (random);
            hold.setHoldSamples (holdSamples);
        }
        levels.push_back (level (random));
        const auto from = levels.size() - std::min (levels.size(), static_cast<std::size_t> (holdSamples) + 1);
        const double expected = *std::max_element (levels.begin() + static_cast<std::ptrdiff_t> (from), levels.end());
        CAPTURE (n, holdSamples);
        const double got = hold.next (levels.back());
        // A window that grows has only what it kept: never more than the plain maximum, and the same once it has filled.
        REQUIRE (got <= expected);
        if (n % 500 >= 41)
            REQUIRE (got == expected);
    }
}

// A loud level for loudMs, then silence for quietMs, then a loud burst: one channel, as the Gate hears it.
Channels loudQuietLoud (double sampleRate, double levelDb, double loudMs, double quietMs, double burstMs)
{
    const auto samples = [&] (double ms) { return static_cast<int> (std::lround (ms * sampleRate / 1000.0)); };
    auto input = test::steadyLevel (1, samples (loudMs), levelDb);
    input.front().resize (input.front().size() + static_cast<std::size_t> (samples (quietMs)), 0.0f);
    const auto burst = test::steadyLevel (1, samples (burstMs), levelDb);
    input.front().insert (input.front().end(), burst.front().begin(), burst.front().end());
    return input;
}

TEST_CASE ("The Gate's latency is its Lookahead budget while Gate Lookahead is on, and 0 while it is off or with no budget")
{
    const GateSettings lookaheadOn { .lookaheadOn = true };
    GateStage stage;
    stage.prepare (48000.0, 2);
    CHECK (stage.latencySamples() == 0);
    stage.setSettings (lookaheadOn, DetectionSource::Internal, {}, true);
    CHECK (stage.latencySamples() == 0);
    stage.prepare (48000.0, 2, 10.0, 10.0);
    CHECK (stage.latencySamples() == 0);
    stage.setSettings (lookaheadOn, DetectionSource::Internal, {}, false);
    CHECK (stage.latencySamples() == 480);
    stage.setSettings ({}, DetectionSource::Internal, {}, false);
    CHECK (stage.latencySamples() == 0);
    stage.prepare (44100.0, 2, 10.0, 10.0);
    stage.setSettings (lookaheadOn, DetectionSource::Internal, {}, true);
    CHECK (stage.latencySamples() == 441);
}

TEST_CASE ("With a Lookahead budget and Gate Lookahead off the Gate gates as with no budget, bit for bit")
{
    const double sampleRate = 48000.0;
    const auto input = loudQuietLoud (sampleRate, -20.0, 50.0, 300.0, 50.0);
    const GateSettings gate { .rangeDb = 30.0, .lookaheadMs = 5.0 };
    CHECK (gated (on (gate), sampleRate, input).audio == gated (on (gate), sampleRate, input, nullptr, DetectionSource::Internal, {}, GateSettings {}.levelHoldMs, 10.0).audio);
}

TEST_CASE ("With Gate Lookahead on at 0 ms the Gate gates as with no budget, delayed by the budget, bit for bit")
{
    const double sampleRate = 48000.0;
    const double budgetMs = GENERATE (1.0, 10.0);
    CAPTURE (budgetMs);
    const auto input = loudQuietLoud (sampleRate, -20.0, 50.0, 300.0, 50.0);
    const GateSettings gate { .rangeDb = 30.0, .lookaheadOn = true };
    const auto plain = gated (on (gate), sampleRate, input).audio.front();
    const auto delayed = gated (on (gate), sampleRate, input, nullptr, DetectionSource::Internal, {}, GateSettings {}.levelHoldMs, budgetMs).audio.front();
    const auto budget = static_cast<std::size_t> (std::lround (budgetMs * sampleRate / 1000.0));
    CHECK (std::all_of (delayed.begin(), delayed.begin() + static_cast<std::ptrdiff_t> (budget), [] (float x) { return x == 0.0f; }));
    CHECK (std::equal (plain.begin(), plain.end() - static_cast<std::ptrdiff_t> (budget), delayed.begin() + static_cast<std::ptrdiff_t> (budget)));
}

TEST_CASE ("Gate Lookahead opens a closed Gate early, so a burst's first samples pass; without it they are lowered")
{
    const double sampleRate = 48000.0, budgetMs = 10.0;
    const auto budget = static_cast<std::size_t> (std::lround (budgetMs * sampleRate / 1000.0));
    // Closed on 300 ms of silence, then a burst 20 dB over Gate Threshold.
    const auto input = loudQuietLoud (sampleRate, -20.0, 0.0, 300.0, 50.0);
    const auto burstAt = static_cast<std::size_t> (std::lround (0.3 * sampleRate)) + budget; // where it comes out
    const auto gainAtBurst = [&] (double lookaheadMs) {
        const GateSettings gate { .rangeDb = 30.0, .lookaheadOn = true, .lookaheadMs = lookaheadMs };
        const auto out = gated (on (gate), sampleRate, input, nullptr, DetectionSource::Internal, {}, GateSettings {}.levelHoldMs, budgetMs).audio.front();
        return static_cast<double> (out[burstAt]) / static_cast<double> (input.front()[burstAt - budget]);
    };
    // Gate Attack's 1 ms pole, 5 ms early: all but open.
    CHECK (std::abs (20.0 * std::log10 (gainAtBurst (5.0))) <= 30.0 * std::exp (-4.9) + 1.0e-3);
    CHECK (20.0 * std::log10 (gainAtBurst (0.0)) <= -25.0);
    // More than the budget is the budget.
    CHECK (gainAtBurst (50.0) == gainAtBurst (budgetMs));
}

TEST_CASE ("With Gate Lookahead on and the Gate off, the audio comes out delayed by the budget, bit for bit")
{
    const auto input = test::noise (2, 4000);
    const auto out = gated ({ .on = false, .thresholdDb = 0.0, .rangeDb = 60.0, .lookaheadOn = true, .lookaheadMs = 3.0 }, 48000.0, input, nullptr, DetectionSource::Internal, {}, 10.0, 10.0).audio;
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        CHECK (std::all_of (out[ch].begin(), out[ch].begin() + 480, [] (float x) { return x == 0.0f; }));
        CHECK (std::equal (input[ch].begin(), input[ch].end() - 480, out[ch].begin() + 480));
    }
}

TEST_CASE ("Switching Gate Lookahead on or off crossfades the audio, with no click, to undelayed or delayed exactly")
{
    // An open Gate on a 70 Hz tone, Gate Lookahead switched at half a second: a jump to the tone 10 ms earlier would
    // step by far more than the tone moves in a sample.
    const double sampleRate = 48000.0;
    const int length = 48000, at = 24000, budget = 480;
    const bool switchOn = GENERATE (true, false);
    CAPTURE (switchOn);
    const Channels input { test::sine (70.0, -20.0, sampleRate, length) };
    const GateSettings before { .thresholdDb = -80.0, .lookaheadOn = ! switchOn }, after { .thresholdDb = -80.0, .lookaheadOn = switchOn };
    GateStage stage;
    stage.prepare (sampleRate, 1, 10.0, 10.0);
    stage.setSettings (on (before), DetectionSource::Internal, {}, true);
    auto audio = input;
    for (int start = 0; start < length; start += runSamples)
    {
        if (start == at)
        {
            stage.setSettings (on (after), DetectionSource::Internal, {}, false);
            CHECK (stage.latencySamples() == (switchOn ? budget : 0));
        }
        float* channels[] = { audio[0].data() + start };
        stage.startRun();
        stage.process ({ channels, 1, runSamples }, nullptr);
    }
    const auto& out = audio.front();
    const auto& in = input.front();
    double largestStep = 0.0, toneStep = 0.0;
    for (std::size_t i = 1; i < out.size(); ++i)
    {
        largestStep = std::max (largestStep, std::abs (static_cast<double> (out[i]) - out[i - 1]));
        toneStep = std::max (toneStep, std::abs (static_cast<double> (in[i]) - in[i - 1]));
    }
    CHECK (largestStep <= 1.01 * toneStep);
    // Settled, the last 0.3 s are the input, delayed by the budget or not, exactly.
    const int delay = switchOn ? budget : 0;
    for (int i = length - 14400; i < length; ++i)
        CHECK (out[static_cast<std::size_t> (i)] == in[static_cast<std::size_t> (i - delay)]);
}

// The Gate in Duck.
GateSettings duck (GateSettings gate = {})
{
    gate.on = true;
    gate.mode = GateMode::Duck;
    return gate;
}

TEST_CASE ("Duck's Attack, Release and the delay before its Release begins are the Gate's, mirrored, at every sample rate", "[sweep]")
{
    // Read against the Gate's own times, measured the same way: dyn-lab's tables round to a hundredth of a microsecond,
    // and where a time constant lands on a sample, float's rounding of the level read puts the crossing a sample
    // either side.
    const auto& response = GENERATE (from_range (gateResponses()));
    const auto& rate = GENERATE_REF (from_range (response.rates));
    CAPTURE (response.command, rate.sampleRate);
    const auto gate = on (response.gate), ducking = duck (response.gate);
    const double quiet = gate.thresholdDb - stepDb, loud = gate.thresholdDb + stepDb;
    const auto within = [] (std::optional<int> a, std::optional<int> b) { return a && b && std::abs (*a - *b) <= 1; };

    // Ducking starts: Gate Range comes in at Gate Attack, from none, with nothing held first, as the Gate opens.
    const double settleSeconds = (rate.step.releaseBegins + 14.0 * gate.releaseMs) / 1000.0;
    const auto opening = test::crossings (reductionAfterStep (gate, rate.sampleRate, quiet, settleSeconds, loud, 0.01), gate.rangeDb, 0.0);
    const auto starting = test::crossings (reductionAfterStep (ducking, rate.sampleRate, quiet, 0.05, loud, 0.01), 0.0, gate.rangeDb);
    CHECK (starting.held == 0);
    CHECK (within (starting.sixtyThree, opening.sixtyThree));
    CHECK (within (starting.ninety, opening.ninety));

    // Ducking stops: after Gate Hold and the level hold, Gate Range goes at Gate Release, as the Gate closes.
    const double stoppingSeconds = (rate.step.releaseBegins + rate.step.release90) / 1000.0 + 0.01;
    const auto closing = test::crossings (reductionAfterStep (gate, rate.sampleRate, loud, 0.05, quiet, stoppingSeconds), 0.0, gate.rangeDb);
    const auto stopping = test::crossings (reductionAfterStep (ducking, rate.sampleRate, loud, 0.05, quiet, stoppingSeconds), gate.rangeDb, 0.0);
    CHECK (std::abs (stopping.held - closing.held) <= 1);
    CHECK (within (stopping.sixtyThree, closing.sixtyThree));
    CHECK (within (stopping.ninety, closing.ninety));
}

TEST_CASE ("Duck lowers a loud input by exactly Gate Range, whatever Gate Ratio and Gate Knee are; a quiet one passes bit for bit")
{
    auto gate = duck();
    gate.inverseRatio = GENERATE (0.0, 0.25, 0.5);
    gate.kneeDb = GENERATE (0.0, 12.0);
    CAPTURE (gate.inverseRatio, gate.kneeDb);
    const auto loud = test::steadyLevel (2, 72000, gate.thresholdDb + stepDb);
    const auto quiet = test::steadyLevel (2, 72000, gate.thresholdDb - stepDb);
    const auto out = gated (gate, 48000.0, loud);
    const auto loudDb = tailLevelsDb (loud, 480), duckedDb = tailLevelsDb (out.audio, 480);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (duckedDb[ch] - (loudDb[ch] - gate.rangeDb)) <= 0.001);
    const auto reduction = reductionDb (out);
    CHECK (std::abs (reduction.back() - gate.rangeDb) <= 1.0e-6);
    CHECK (gated (gate, 48000.0, quiet).audio == quiet);
}

TEST_CASE ("Duck with no key passes the audio bit for bit: External with no Sidechain connected, or a silent one")
{
    const auto gate = duck();
    const auto loud = test::steadyLevel (2, 72000, gate.thresholdDb + stepDb);
    CHECK (gated (gate, 48000.0, loud, nullptr, DetectionSource::External).audio == loud);
    const Channels silence (2, std::vector<float> (72000, 0.0f));
    CHECK (gated (gate, 48000.0, loud, &silence, DetectionSource::External).audio == loud);
}

TEST_CASE ("With External, a loud Sidechain ducks a quiet main by Gate Range")
{
    const auto gate = duck();
    const auto loud = test::steadyLevel (2, 72000, gate.thresholdDb + stepDb);
    const auto quiet = test::steadyLevel (2, 72000, gate.thresholdDb - stepDb);
    const auto duckedDb = tailLevelsDb (gated (gate, 48000.0, quiet, &loud, DetectionSource::External).audio, 480);
    const auto quietDb = tailLevelsDb (quiet, 480);
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (std::abs (duckedDb[ch] - (quietDb[ch] - gate.rangeDb)) <= 0.001);
}

TEST_CASE ("Duck's Release begins after Gate Hold and the level hold together, as the Gate's does")
{
    const double sampleRate = 48000.0, sampleMs = 1000.0 / sampleRate;
    const double levelHoldMs = GENERATE (0.0, 2.5, 10.0, 25.0);
    const double holdMs = GENERATE (0.0, 20.0);
    CAPTURE (levelHoldMs, holdMs);
    const auto gate = duck ({ .holdMs = holdMs, .levelHoldMs = levelHoldMs });
    auto input = test::steadyLevel (1, 2400, gate.thresholdDb + stepDb);
    const auto after = test::steadyLevel (1, 24000, gate.thresholdDb - stepDb);
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (gate, sampleRate, input, nullptr, DetectionSource::Internal, {}, 25.0));
    const auto stopping = test::crossings ({ reduction.begin() + 2400, reduction.end() }, gate.rangeDb, 0.0);
    REQUIRE (stopping.ninety);
    CHECK (std::abs (stopping.held * sampleMs - (holdMs + levelHoldMs)) <= sampleMs);
}

TEST_CASE ("The hysteresis sets how far under Gate Threshold the held level falls before Duck stops ducking")
{
    const double sampleRate = 48000.0;
    const double hysteresisDb = GENERATE (0.0, 2.0, 6.0, 12.0);
    const double underDb = GENERATE (1.0, 4.0, 9.0);
    CAPTURE (hysteresisDb, underDb);
    const auto gate = duck ({ .hysteresisDb = hysteresisDb });
    auto input = test::steadyLevel (1, 4800, gate.thresholdDb + 10.0);
    const auto after = test::steadyLevel (1, 96000, gate.thresholdDb - underDb);
    input.front().insert (input.front().end(), after.front().begin(), after.front().end());
    const auto reduction = reductionDb (gated (gate, sampleRate, input));
    const bool stops = underDb > hysteresisDb;
    if (stops)
        CHECK (reduction.back() <= 1.0e-6);
    else
        CHECK (std::abs (reduction.back() - gate.rangeDb) <= 1.0e-6);
}

TEST_CASE ("A level back above the closing level restarts Duck's Gate Hold, so ducking holds through a short dip")
{
    const double sampleRate = 48000.0;
    const auto gate = duck ({ .holdMs = 20.0 });
    // Loud, then 15 ms well under, then 3 dB under Gate Threshold (above the closing level) for 15 ms, then 15 ms well
    // under: no stretch under the closing level is as long as Gate Hold and the level hold together.
    Channels input (1);
    for (const auto& [ms, db] : { std::pair { 100.0, 10.0 }, { 15.0, -30.0 }, { 15.0, -3.0 }, { 15.0, -30.0 } })
    {
        const auto part = test::steadyLevel (1, static_cast<int> (ms * sampleRate / 1000.0), gate.thresholdDb + db);
        input.front().insert (input.front().end(), part.front().begin(), part.front().end());
    }
    const auto reduction = reductionDb (gated (gate, sampleRate, input));
    CHECK (*std::min_element (reduction.begin() + 4800, reduction.end()) >= gate.rangeDb - 1.0e-6);
}

TEST_CASE ("Switching between Gate and Duck glides the Gain Reduction at Gate Attack, as an opening Gate or a starting Duck does")
{
    const double sampleRate = 48000.0;
    const bool toDuck = GENERATE (true, false);
    CAPTURE (toDuck);
    // A level 20 dB over Gate Threshold: the Gate leaves it, Duck lowers it by Gate Range.
    const GateSettings gate = on ({ .attackMs = 1.0, .releaseMs = 100.0 });
    auto from = gate, to = gate;
    (toDuck ? to : from).mode = GateMode::Duck;
    const int length = 96000, switchAt = 24000;
    const auto input = test::steadyLevel (1, length, gate.thresholdDb + stepDb);
    auto audio = input;
    GateStage stage;
    stage.prepare (sampleRate, 1);
    stage.setSettings (from, DetectionSource::Internal, {}, true);
    std::vector<double> reduction (static_cast<std::size_t> (length), 0.0);
    for (int start = 0; start < length; start += runSamples)
    {
        if (start == switchAt)
            stage.setSettings (to, DetectionSource::Internal, {}, false);
        float* channels[] = { audio.front().data() + start };
        stage.startRun();
        stage.process ({ channels, 1, runSamples }, nullptr, [] (double) {});
        for (int i = start; i < start + runSamples; ++i)
            reduction[static_cast<std::size_t> (i)] = -20.0 * std::log10 (static_cast<double> (audio.front()[static_cast<std::size_t> (i)]) / input.front()[static_cast<std::size_t> (i)]);
    }
    // On a loud level, Duck's Gain Reduction comes in as ducking starts and the Gate's goes as it opens: both at Gate
    // Attack. Each sample moves no more than Gate Attack's pole steps from the whole of Gate Range, so it glides.
    const double largestStep = gate.rangeDb * (1.0 - pole (gate.attackMs, sampleRate));
    double largest = 0.0;
    for (std::size_t i = 1; i < reduction.size(); ++i)
        largest = std::max (largest, std::abs (reduction[i] - reduction[i - 1]));
    CHECK (largest <= largestStep * 1.001 + 1.0e-5);
    CHECK (std::abs (reduction[static_cast<std::size_t> (switchAt) - 1] - (toDuck ? 0.0 : gate.rangeDb)) <= 1.0e-5);
    CHECK (std::abs (reduction.back() - (toDuck ? gate.rangeDb : 0.0)) <= 1.0e-5);
}

// How Gate Lookahead moves while a detection-signal test plays: off, on, switched on or off half way, or on with Gate
// Lookahead gliding from 2 ms to 8 ms half way.
enum class LookaheadMove
{
    off,
    on,
    switchOn,
    switchOff,
    glide
};

// The settings a detection-signal test plays at the start (first) or from half way (second).
GateSettings lookaheadSettings (LookaheadMove move, bool second)
{
    GateSettings gate { .on = true, .thresholdDb = -25.0, .rangeDb = 40.0, .attackMs = 0.5, .releaseMs = 30.0, .holdMs = 5.0, .lookaheadMs = 4.0 };
    gate.lookaheadOn = move == LookaheadMove::on || move == LookaheadMove::glide || (move == LookaheadMove::switchOn) == second;
    if (move == LookaheadMove::off)
        gate.lookaheadOn = false;
    if (move == LookaheadMove::glide)
        gate.lookaheadMs = second ? 8.0 : 2.0;
    return gate;
}

// A signal whose level comes and goes, so the Gate opens and closes: noise under a 3 Hz swell from about -60 dBFS to
// -10 dBFS.
Channels swelling (int numChannels, int numSamples, double sampleRate, std::uint32_t seed)
{
    auto signal = test::noise (numChannels, numSamples, seed);
    for (auto& channel : signal)
        for (std::size_t i = 0; i < channel.size(); ++i)
            channel[i] *= static_cast<float> (0.3 * std::pow (0.5 + 0.5 * std::sin (2.0 * 3.141592653589793 * 3.0 * static_cast<double> (i) / sampleRate), 3.0));
    return signal;
}

TEST_CASE ("detectionSignal() is the detection signal the Gate's gain computer read, sample for sample, with Gate Lookahead off, on, switching and gliding")
{
    // A second Gate with no Detection EQ and no Lookahead budget, listening to the first's detectionSignal() as its
    // Sidechain, asks for the same Gain Reduction at every sample only if that is what the first one read.
    const double sampleRate = 48000.0;
    const int length = 24000, half = 12000;
    const auto move = GENERATE (LookaheadMove::off, LookaheadMove::on, LookaheadMove::switchOn, LookaheadMove::switchOff, LookaheadMove::glide);
    // Internal on a mono and a stereo main, and External with a mono and a stereo key under each.
    const auto [source, mainChannels, keyChannels] = GENERATE (table<DetectionSource, int, int> ({ { DetectionSource::Internal, 1, 1 },
                                                                                                    { DetectionSource::Internal, 2, 2 },
                                                                                                    { DetectionSource::External, 1, 1 },
                                                                                                    { DetectionSource::External, 1, 2 },
                                                                                                    { DetectionSource::External, 2, 1 },
                                                                                                    { DetectionSource::External, 2, 2 } }));
    CAPTURE (static_cast<int> (move), source == DetectionSource::External, mainChannels, keyChannels);
    DetectionEq eq;
    eq.highPass.on = true;
    eq.highPass.filter.frequency = 150.0;
    const auto input = swelling (mainChannels, length, sampleRate, 3);
    const auto key = swelling (keyChannels, length, sampleRate, 4);
    auto audio = input;
    const auto ones = test::constantLevel (mainChannels, runSamples, 0.0);

    GateStage stage, listener;
    stage.prepare (sampleRate, mainChannels, 10.0, 10.0);
    listener.prepare (sampleRate, mainChannels, 10.0);
    const auto set = [&] (bool second, bool snap) {
        const auto gate = lookaheadSettings (move, second);
        stage.setSettings (gate, source, eq, snap);
        auto plain = gate;
        plain.lookaheadOn = false;
        listener.setSettings (plain, DetectionSource::External, {}, snap);
    };
    set (false, true);
    std::vector<double> gains, heardGains;
    for (int start = 0; start < length; start += runSamples)
    {
        if (start == half)
            set (true, false);
        std::vector<float*> mainPointers;
        for (auto& channel : audio)
            mainPointers.push_back (channel.data() + start);
        std::vector<const float*> keyPointers;
        for (const auto& channel : key)
            keyPointers.push_back (channel.data() + start);
        const ConstAudioBlock keyBlock { keyPointers.data(), keyChannels, runSamples };
        stage.startRun();
        stage.process ({ mainPointers.data(), mainChannels, runSamples }, source == DetectionSource::External ? &keyBlock : nullptr,
                       [&] (double gain) { gains.push_back (gain); });

        const auto& heard = stage.detectionSignal();
        REQUIRE (heard.numSamples == runSamples);
        Channels followed;
        for (int ch = 0; ch < mainChannels; ++ch)
            followed.emplace_back (heard.channelFollowedBy (ch), heard.channelFollowedBy (ch) + runSamples);
        if (mainChannels == 2 && source == DetectionSource::Internal)
            for (int i = 0; i < runSamples; ++i)
            {
                const auto s = static_cast<std::size_t> (i);
                CHECK (heard.mid[i] == encodeMid (followed[0][s], followed[1][s]));
                CHECK (heard.side[i] == encodeSide (followed[0][s], followed[1][s]));
            }
        std::vector<const float*> followedPointers;
        for (const auto& channel : followed)
            followedPointers.push_back (channel.data());
        const ConstAudioBlock heardBlock { followedPointers.data(), mainChannels, runSamples };
        auto unity = ones;
        std::vector<float*> unityPointers;
        for (auto& channel : unity)
            unityPointers.push_back (channel.data());
        listener.startRun();
        listener.process ({ unityPointers.data(), mainChannels, runSamples }, &heardBlock, [&] (double gain) { heardGains.push_back (gain); });
    }
    // The Gate opened and closed, so the comparison reaches both.
    CHECK (std::count_if (gains.begin(), gains.end(), [] (double g) { return g < 0.1; }) > 1000);
    CHECK (gains.size() < static_cast<std::size_t> (length - 1000));
    CHECK (gains == heardGains);
}

TEST_CASE ("Delayed by detectionLeadSamples(), the detection signal plays in time with the audio the Gate plays")
{
    // Internal with no Detection EQ: the detection signal is the input. The Gate's audio is the input delayed by its
    // latency, and the detection signal the latency less its lead.
    const double sampleRate = 48000.0;
    const int length = 24000, half = 12000, budget = 480;
    const auto move = GENERATE (LookaheadMove::off, LookaheadMove::on, LookaheadMove::switchOn, LookaheadMove::switchOff, LookaheadMove::glide);
    CAPTURE (static_cast<int> (move));
    const auto input = swelling (2, length, sampleRate, 5);
    auto audio = input;
    GateStage stage;
    stage.prepare (sampleRate, 2, 10.0, 10.0);
    stage.setSettings (lookaheadSettings (move, false), DetectionSource::Internal, {}, true);
    std::vector<int> leads;
    for (int start = 0; start < length; start += runSamples)
    {
        if (start == half)
            stage.setSettings (lookaheadSettings (move, true), DetectionSource::Internal, {}, false);
        float* channels[] = { audio[0].data() + start, audio[1].data() + start };
        stage.startRun();
        stage.process ({ channels, 2, runSamples }, nullptr);
        const int lead = stage.detectionLeadSamples();
        leads.push_back (lead);
        const int behind = stage.latencySamples() - lead;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < runSamples; ++i)
            {
                const int from = start + i - behind;
                const float expected = from >= 0 ? input[static_cast<std::size_t> (ch)][static_cast<std::size_t> (from)] : 0.0f;
                if (stage.detectionSignal().channelFollowedBy (ch)[i] != expected)
                {
                    FAIL_CHECK ("sample " << start + i << " channel " << ch);
                    return;
                }
            }
    }
    if (move == LookaheadMove::glide)
    {
        // Gate Lookahead glides from 2 ms to 8 ms: the lead steps from 96 samples to 384.
        CHECK (leads.front() == 96);
        CHECK (leads.back() == 384);
        CHECK (std::is_sorted (leads.begin(), leads.end()));
    }
    // Gate Lookahead on at 4 ms leads by 192 samples; off, by none.
    if (move == LookaheadMove::on || move == LookaheadMove::switchOn)
        CHECK (leads.back() == 192);
    if (move == LookaheadMove::off || move == LookaheadMove::switchOff)
        CHECK (leads.back() == 0);
}

TEST_CASE ("The Gate never allocates once prepared, whatever it hears and however its settings move")
{
    const auto input = test::noise (2, runSamples);
    auto audio = input;
    float* channels[] = { audio[0].data(), audio[1].data() };
    const float* keyChannels[] = { input[0].data(), input[1].data() };
    const ConstAudioBlock key { keyChannels, 2, runSamples };
    GateStage stage;
    stage.prepare (48000.0, 2, 50.0, 10.0);
    stage.setSettings (on(), DetectionSource::Internal, {}, true);
    double noted = 0.0;

    test::AllocationGuard guard;
    for (int run = 0; run < 1024; ++run)
    {
        if (run % 128 == 0)
        {
            const GateSettings gate { .on = run % 256 == 0,
                                     .mode = run % 640 == 128 ? GateMode::Duck : GateMode::Gate,
                                     .thresholdDb = run % 384 == 0 ? -10.0 : -60.0,
                                     .inverseRatio = run % 640 == 0 ? 0.5 : 0.0,
                                     .kneeDb = run % 384 == 0 ? 12.0 : 0.0,
                                     .levelHoldMs = run % 512 == 0 ? 50.0 : 1.0,
                                     .lookaheadOn = run % 384 != 0,
                                     .lookaheadMs = run % 256 == 0 ? 10.0 : 2.5, .style = static_cast<GateStyle> ((run / 128) % 6) };
            stage.setSettings (gate, run % 3 == 0 ? DetectionSource::External : DetectionSource::Internal, {}, false);
        }
        audio = input;
        channels[0] = audio[0].data();
        channels[1] = audio[1].data();
        stage.startRun();
        stage.process ({ channels, 2, runSamples }, run % 2 == 0 ? &key : nullptr, [&] (double gain) { noted += gain; });
        noted += stage.detectionSignal().channelFollowedBy (1)[runSamples - 1] + stage.detectionLeadSamples();
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Drums follows a cubic opening on an external hit and retains the close curve")
{
    const int rate = GENERATE (48000, 96000, 192000);
    const auto hit = static_cast<std::size_t> (rate / 2);
    Channels key { std::vector<float> (2 * hit, 0.0001f) };
    std::fill_n (key[0].begin() + static_cast<std::ptrdiff_t> (hit), rate / 10, 0.25f);
    Channels track { std::vector<float> (2 * hit, 0.2f), std::vector<float> (2 * hit, -0.1f) };
    const auto play = [&] (GateStyle style) {
        return gated (on ({ .rangeDb = 40.0, .attackMs = 1.0, .releaseMs = 20.0, .style = style }),
                      rate, track, &key, DetectionSource::External);
    };
    const auto fast = play (GateStyle::Drums);
    const auto classic = play (GateStyle::Classic);
    const auto n = static_cast<std::size_t> (rate / 1000);
    CHECK (std::abs (gainToDecibels (fast.gains[hit + n / 2 - 1]) + 5.0) < 0.001);
    CHECK (fast.gains[hit + n - 1] > 0.9999);
    CHECK (classic.gains[hit + n - 1] < 0.2);
    CHECK (std::equal (fast.gains.begin(), fast.gains.begin() + rate / 2, classic.gains.begin()));
    CHECK (std::equal (fast.gains.begin() + rate * 3 / 5, fast.gains.end(), classic.gains.begin() + rate * 3 / 5));
    for (auto i = hit; i < hit + n; ++i)
    {
        REQUIRE (fast.gains[i] >= fast.gains[i - 1]);
        REQUIRE (std::abs (fast.audio[0][i] + 2 * fast.audio[1][i]) < 1.0e-7f);
    }
}

TEST_CASE ("Gate styles use the selected opening and peak memory and never colour Duck or Auto")
{
    const auto style = GENERATE (GateStyle::Classic, GateStyle::Clean, GateStyle::Drums, GateStyle::Vocal, GateStyle::Guitar, GateStyle::Bass);
    Channels input { std::vector<float> (48000, 0.00001f) };
    std::fill_n (input[0].begin() + 12000, 4800, 0.25f);
    const auto run = [&] (GateStyle response, GateMode mode, bool automatic) {
        return gated (on ({ .automatic = automatic, .mode = mode, .rangeDb = 40.0, .releaseMs = 5.0,
                            .holdMs = 0.0, .style = response }), 48000, input, nullptr, DetectionSource::Internal, {}, maxStyleHoldMs).gains;
    };
    const auto curve = run (style, GateMode::Gate, false);
    const double half = style == GateStyle::Clean ? 20.0 : style == GateStyle::Drums ? 5.0 :
                        style == GateStyle::Vocal || style == GateStyle::Guitar ? 10.0 : 40.0 * std::exp (-0.5);
    CHECK (std::abs (gainToDecibels (curve[12023]) + half) < 0.001);
    const int ms = style == GateStyle::Bass ? 25 : style == GateStyle::Clean ? 18 : style == GateStyle::Vocal ? 35 : 10;
    const auto close = static_cast<std::size_t> (16800 + 48 * ms);
    CHECK (curve[close - 1] > 0.99999);
    CHECK (curve[close] < 0.999);
    CHECK (run (style, GateMode::Duck, false) == run (GateStyle::Classic, GateMode::Duck, false));
    CHECK (run (style, GateMode::Gate, true) == run (GateStyle::Classic, GateMode::Gate, true));
}

TEST_CASE ("Changing Gate Style mid-hit keeps the envelope continuous across run boundaries")
{
    GateStage stage;
    stage.prepare (48000, 1, maxStyleHoldMs);
    GateSettings gate { .on = true, .rangeDb = 40.0, .attackMs = 10.0, .releaseMs = 10.0 };
    stage.setSettings (gate, DetectionSource::Internal, {}, true);
    std::vector<float> audio (runSamples);
    float* channel = audio.data();
    float previous = 0.01f;
    for (int run = 0; run < 1800; ++run)
    {
        const bool hit = run >= 1500;
        const float amplitude = hit ? 0.25f : 0.0001f;
        if (hit)
        {
            gate.style = static_cast<GateStyle> (((run - 1500) / 5) % 6);
            stage.setSettings (gate, DetectionSource::Internal, {}, false);
        }
        std::fill (audio.begin(), audio.end(), amplitude);
        stage.startRun();
        stage.process ({ &channel, 1, runSamples }, nullptr);
        if (hit)
            for (const auto sample : audio)
            {
                const float gain = sample / amplitude;
                REQUIRE (gain >= previous - 1.0e-6f);
                REQUIRE (gain - previous < 0.01f);
                previous = gain;
            }
    }
    CHECK (previous > 0.999f);
}
