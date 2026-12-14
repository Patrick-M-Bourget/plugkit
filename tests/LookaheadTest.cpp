// Lookahead. The step response is ported from comp1's tests/engine/LookaheadTest.cpp (comp1 at 754016a): dyn-lab's
// rows for the Clean Character, read off the shared compressor model (DynamicsModel.h) fed the delayed detection
// signal, in place of comp1's Engine; the rows for comp1's other Characters stay in comp1. The rest is new here, where
// comp1 tested the stage through its Engine: the two delays, the run grid, a switch to delayed, the glide, and
// allocations.

#include "DynamicsModel.h"

#include "plugkit/Lookahead.h"
#include "plugkit/Placement.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{

using Channels = std::vector<std::vector<float>>;

// A ramp per channel: channel 0 sample n is n + 1 and channel 1 is 1001 + n, so silence (0), the two channels and
// every sample can be told apart.
Channels ramps (int numChannels, int length)
{
    Channels channels (static_cast<std::size_t> (numChannels), std::vector<float> (static_cast<std::size_t> (length)));
    for (int n = 0; n < length; ++n)
    {
        channels[0][static_cast<std::size_t> (n)] = static_cast<float> (n + 1);
        if (numChannels > 1)
            channels[1][static_cast<std::size_t> (n)] = 1001.0f + static_cast<float> (n);
    }
    return channels;
}

// sample n of channel, delayed by delay: silence before the delay has filled.
float delayedSample (const std::vector<float>& channel, int n, int delay)
{
    return n < delay ? 0.0f : channel[static_cast<std::size_t> (n - delay)];
}

// What came out of a detection stage and Lookahead, sample by sample.
struct Played
{
    Channels audio;     // the audio, after Lookahead
    Channels followed;  // per audio channel, what it follows in the detection signal Lookahead returned
    std::vector<float> mid, side;
    std::vector<int> runPositions; // each piece's detection signal's, in order
    std::vector<int> pieceStarts;  // where each piece started
};

// The pieces a stream is cut into, cycling: never across a run's end.
const std::vector<int> pieceSizes { 3, 13, 16, 5, 5, 6, 1, 15, 16 };

// main through a detection stage (Internal, or External from sidechain) and a Lookahead stage, in pieces, delayed from
// sample delayedFrom on (a piece's start; 0 for all of it). setLookahead, when given, runs before each piece with the piece's first sample.
template <typename SetLookahead>
Played played (const Channels& main, double sampleRate, int budget, int delayedFrom, SetLookahead setLookahead, const Channels* sidechain = nullptr)
{
    const int numChannels = static_cast<int> (main.size());
    const int length = static_cast<int> (main.front().size());
    DetectionStage detection;
    detection.prepare (sampleRate, numChannels, runSamples);
    if (sidechain != nullptr)
        detection.setSource (DetectionSource::External);
    LookaheadStage lookahead;
    lookahead.prepare (sampleRate, numChannels, runSamples, budget);

    Played out;
    auto audio = main;
    out.followed.assign (static_cast<std::size_t> (numChannels), {});
    int gridPosition = 0;
    for (int start = 0, piece = 0; start < length; ++piece)
    {
        const int size = std::min (pieceSizes[static_cast<std::size_t> (piece) % pieceSizes.size()], length - start);
        setLookahead (lookahead, start);
        if (gridPosition == 0)
            lookahead.startRun();
        std::vector<const float*> mainPointers;
        std::vector<float*> audioPointers;
        for (auto& channel : audio)
        {
            mainPointers.push_back (channel.data() + start);
            audioPointers.push_back (channel.data() + start);
        }
        std::vector<const float*> sidechainPointers;
        ConstAudioBlock key;
        if (sidechain != nullptr)
        {
            for (const auto& channel : *sidechain)
                sidechainPointers.push_back (channel.data() + start);
            key = { sidechainPointers.data(), static_cast<int> (sidechainPointers.size()), size };
        }
        const auto detected = detection.process ({ mainPointers.data(), numChannels, size }, sidechain != nullptr ? &key : nullptr);
        const bool delayed = start >= delayedFrom;
        const auto heard = lookahead.process (detected, { audioPointers.data(), numChannels, size }, delayed);
        for (int ch = 0; ch < numChannels; ++ch)
            out.followed[static_cast<std::size_t> (ch)].insert (out.followed[static_cast<std::size_t> (ch)].end(), heard.channelFollowedBy (ch), heard.channelFollowedBy (ch) + size);
        out.mid.insert (out.mid.end(), heard.mid, heard.mid + size);
        out.side.insert (out.side.end(), heard.side, heard.side + size);
        out.runPositions.push_back (heard.runPosition);
        out.pieceStarts.push_back (start);
        start += size;
        gridPosition = (gridPosition + size) % runSamples;
    }
    out.audio = audio;
    return out;
}

Played playedAt (const Channels& main, double sampleRate, int budget, double lookaheadMs, bool delayed = true)
{
    return played (main, sampleRate, budget, delayed ? 0 : static_cast<int> (main.front().size()), [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (lookaheadMs, true);
    });
}

constexpr double sampleRate = 48000.0;
constexpr int budget = 48; // 1 ms

double msOf (int samples)
{
    return samples * 1000.0 / sampleRate;
}

} // namespace

TEST_CASE ("Not delayed, Lookahead leaves the audio alone and hands back the detection signal as it came")
{
    const auto main = ramps (2, 200);
    const auto out = playedAt (main, sampleRate, budget, msOf (10), false);
    CHECK (out.audio == main);
    CHECK (out.followed == main);
    for (std::size_t i = 0; i < out.runPositions.size(); ++i)
        CHECK (out.runPositions[i] == out.pieceStarts[i] % runSamples);
}

TEST_CASE ("Delayed, the audio is delayed by the budget and the detection signal by the budget less Lookahead, Mid and Side with it")
{
    const int numChannels = GENERATE (1, 2);
    const int lookaheadSamples = GENERATE (0, 1, 17, budget - 1, budget);
    CAPTURE (numChannels, lookaheadSamples);
    const auto main = ramps (numChannels, 300);
    const auto out = playedAt (main, sampleRate, budget, msOf (lookaheadSamples));
    const int detectionDelay = budget - lookaheadSamples;

    for (int n = 0; n < 300; ++n)
    {
        CAPTURE (n);
        for (std::size_t ch = 0; ch < main.size(); ++ch)
        {
            REQUIRE (out.audio[ch][static_cast<std::size_t> (n)] == delayedSample (main[ch], n, budget));
            REQUIRE (out.followed[ch][static_cast<std::size_t> (n)] == delayedSample (main[ch], n, detectionDelay));
        }
        const float left = delayedSample (main[0], n, detectionDelay), right = delayedSample (main.back(), n, detectionDelay);
        REQUIRE (out.mid[static_cast<std::size_t> (n)] == (numChannels == 2 ? encodeMid (left, right) : left));
        REQUIRE (out.side[static_cast<std::size_t> (n)] == (numChannels == 2 ? encodeSide (left, right) : left));
    }
    // The detection signal's place in the run grid is delayed with it.
    for (std::size_t i = 0; i < out.runPositions.size(); ++i)
    {
        CAPTURE (i);
        CHECK (out.runPositions[i] == ((out.pieceStarts[i] - detectionDelay) % runSamples + runSamples) % runSamples);
    }
}

TEST_CASE ("Lookahead past the budget is the budget: the detection signal is not delayed at all")
{
    const auto main = ramps (1, 200);
    const auto out = playedAt (main, sampleRate, budget, msOf (budget * 3));
    CHECK (out.followed == main);
    for (int n = 0; n < 200; ++n)
        REQUIRE (out.audio[0][static_cast<std::size_t> (n)] == delayedSample (main[0], n, budget));
}

TEST_CASE ("Both delays are fed while not delayed, so a switch to delayed starts from the latest audio")
{
    const int lookaheadSamples = 12;
    const auto main = ramps (2, 256);
    const int switchAt = 128; // a piece's start
    const auto out = played (main, sampleRate, budget, switchAt, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (msOf (lookaheadSamples), true);
    });
    for (int n = 0; n < 256; ++n)
    {
        CAPTURE (n);
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            const bool delayed = n >= switchAt;
            REQUIRE (out.audio[ch][static_cast<std::size_t> (n)] == (delayed ? delayedSample (main[ch], n, budget) : main[ch][static_cast<std::size_t> (n)]));
            REQUIRE (out.followed[ch][static_cast<std::size_t> (n)] == (delayed ? delayedSample (main[ch], n, budget - lookaheadSamples) : main[ch][static_cast<std::size_t> (n)]));
        }
    }
}

TEST_CASE ("Under a mono main, the louder of a stereo Sidechain's two channels is what Lookahead delays")
{
    const auto main = ramps (1, 160);
    Channels sidechain (2, std::vector<float> (160));
    for (std::size_t n = 0; n < 160; ++n)
    {
        sidechain[0][n] = n % 2 == 0 ? 0.5f : -0.1f;
        sidechain[1][n] = n % 3 == 0 ? -0.75f : 0.2f;
    }
    std::vector<float> louder (160);
    for (std::size_t n = 0; n < 160; ++n)
        louder[n] = std::abs (sidechain[1][n]) > std::abs (sidechain[0][n]) ? sidechain[1][n] : sidechain[0][n];
    const int lookaheadSamples = 20;
    const auto out = played (main, sampleRate, budget, 0, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (msOf (lookaheadSamples), true);
    }, &sidechain);
    for (int n = 0; n < 160; ++n)
    {
        CAPTURE (n);
        REQUIRE (out.followed[0][static_cast<std::size_t> (n)] == delayedSample (louder, n, budget - lookaheadSamples));
        REQUIRE (out.audio[0][static_cast<std::size_t> (n)] == delayedSample (main[0], n, budget));
    }
}

TEST_CASE ("A Lookahead change glides: the detection signal's delay moves a few samples a run, one way, to exactly the new Lookahead")
{
    const int length = 9600; // 200 ms
    const auto main = ramps (1, length);
    const int fromSamples = 4, toSamples = 44, changeAt = 960;
    const auto out = played (main, sampleRate, budget, 0, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (msOf (fromSamples), true);
        if (start == changeAt)
            stage.setLookahead (msOf (toSamples), false);
    });
    // Once the delay has filled, the ramp shows the delay each sample was read at.
    std::optional<int> last;
    for (int n = budget; n < length; ++n)
    {
        CAPTURE (n);
        const int delay = n + 1 - static_cast<int> (out.followed[0][static_cast<std::size_t> (n)]);
        if (n < changeAt)
            REQUIRE (delay == budget - fromSamples);
        if (last)
        {
            REQUIRE (delay <= *last); // shorter, never back
            REQUIRE (*last - delay <= 4); // and only by what a run's step of the glide moves it
        }
        last = delay;
    }
    CHECK (*last == budget - toSamples);
    // The audio's delay never moves.
    for (int n = budget; n < length; ++n)
        REQUIRE (out.audio[0][static_cast<std::size_t> (n)] == delayedSample (main[0], n, budget));
}

// detectionDelaySamples() reports the delay the piece ending just before each start was read at, glide included.
TEST_CASE ("detectionDelaySamples() is the delay the detection signal was read at, while Lookahead glides too")
{
    const int length = 9600; // 200 ms
    const auto main = ramps (1, length);
    const int fromSamples = 4, toSamples = 44, changeAt = 960;
    std::vector<std::pair<int, int>> readings;
    const auto out = played (main, sampleRate, budget, 0, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (msOf (fromSamples), true);
        if (start == changeAt)
            stage.setLookahead (msOf (toSamples), false);
        if (start > budget)
            readings.push_back ({ start, stage.detectionDelaySamples() });
    });
    REQUIRE (! readings.empty());
    for (const auto& reading : readings)
    {
        const int s = reading.first, said = reading.second;
        CAPTURE (s);
        const int measured = s - static_cast<int> (out.followed[0][static_cast<std::size_t> (s - 1)]);
        REQUIRE (said == measured);
    }
    CHECK (readings.front().second == budget - fromSamples);
    CHECK (readings.back().second == budget - toSamples);
}

// A snap setLookahead at 17.75 samples rounds to 18, and the delay stays 0 until a piece is delayed.
TEST_CASE ("detectionDelaySamples() rounds Lookahead to the nearest sample, and reads 0 until a process() is delayed")
{
    const auto main = ramps (1, 400);
    const int delayedFrom = 160; // a piece start: the piece sizes sum to 80
    std::vector<std::pair<int, int>> readings;
    played (main, sampleRate, budget, delayedFrom, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (17.75 * 1000.0 / sampleRate, true); // 17.75 samples, rounded to 18
        if (start > 0)
            readings.push_back ({ start, stage.detectionDelaySamples() });
    });
    int beforeDelayed = 0, atDelayed = 0;
    for (const auto& reading : readings)
    {
        const int s = reading.first, said = reading.second;
        CAPTURE (s);
        if (s <= delayedFrom)
        {
            REQUIRE (said == 0);
            ++beforeDelayed;
        }
        else
        {
            REQUIRE (said == budget - 18);
            ++atDelayed;
        }
    }
    REQUIRE (beforeDelayed > 0);
    REQUIRE (atDelayed > 0);
}

namespace
{

// A step response's times in ms, as dyn-lab's step --lookahead prints them: Attack counts from the step in the delayed
// audio the listener hears, Hold from when the detector meets the step down, and Release from when it begins.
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
    double lookaheadMs;
    double gainReductionDb; // the Gain Reduction 20 dB over Threshold: (1 - 1/Ratio) 20 dB
    std::vector<Rate> rates;
};

// Each table is the output of the dyn-lab command named with it, copied as printed (comp1 at 754016a).
const std::vector<Response>& responses()
{
    static const std::vector<Response> all {
        { "python3 tools/dyn-lab/dynlab.py step --lookahead 5",
          {},
          5.0,
          15.0,
          { { 44100, { 5.0000, 18.0385, 100.0227, 230.2721, 0.0000 } },
            { 48000, { 5.0208, 18.0417, 100.0208, 230.2708, 0.0000 } },
            { 96000, { 5.0104, 18.0312, 100.0104, 230.2604, 0.0000 } } } },
        { "python3 tools/dyn-lab/dynlab.py step --lookahead 2 --attack 0.5 --release 50 --hold 20",
          { .attackMs = 0.5, .releaseMs = 50.0, .holdMs = 20.0 },
          2.0,
          15.0,
          { { 44100, { -1.4785, -0.8435, 50.0227, 115.1474, 20.0000 } },
            { 48000, { -1.5000, -0.8333, 50.0000, 115.1458, 20.0000 } },
            { 96000, { -1.5000, -0.8438, 50.0104, 115.1354, 20.0000 } } } },
    };
    return all;
}

constexpr double stepDb = 20.0;

// The Gain Reduction the model asks for at each sample of the audio after Lookahead, from fromDb held for seconds to
// toDb held for seconds, with a Lookahead budget of budgetSamples: values[0] is where the step is in the input, so
// the listener hears it budgetSamples later.
std::vector<double> reductionAfterStep (const Response& response, double rate, int budgetSamples, double fromDb, double toDb, double seconds)
{
    const auto before = test::steadyLevel (1, static_cast<int> (seconds * rate), fromDb);
    const auto after = test::steadyLevel (1, static_cast<int> (seconds * rate), toDb);
    Channels main { before.front() };
    main.front().insert (main.front().end(), after.front().begin(), after.front().end());
    const auto out = played (main, rate, budgetSamples, 0, [&] (LookaheadStage& stage, int start) {
        if (start == 0)
            stage.setLookahead (response.lookaheadMs, true);
    });
    test::Compressor compressor (response.settings, rate);
    const auto reduction = compressor.process (out.followed.front());
    return { reduction.begin() + static_cast<std::ptrdiff_t> (before.front().size()), reduction.end() };
}

} // namespace

TEST_CASE ("Lookahead's step response matches dyn-lab's within one sample, against the delayed audio", "[sweep]")
{
    const auto& response = GENERATE (from_range (responses()));
    const auto& rate = GENERATE_REF (from_range (response.rates));
    CAPTURE (response.command, rate.sampleRate);
    const double sampleMs = 1000.0 / rate.sampleRate;
    const double quiet = response.settings.thresholdDb - stepDb, loud = response.settings.thresholdDb + stepDb;
    // A budget of 10 ms, comp1's largest Lookahead.
    const int stepBudget = static_cast<int> (std::ceil (10.0 * rate.sampleRate / 1000.0));

    // Up, for Attack, from the step the listener hears, stepBudget after the input's: counted from the input's step,
    // so a Gain Reduction that starts before the step is heard is measured too, then moved to count from it.
    const auto attack = test::crossings (reductionAfterStep (response, rate.sampleRate, stepBudget, quiet, loud, 1.0), 0.0, response.gainReductionDb);
    REQUIRE (attack.ninety);
    CHECK (std::abs ((*attack.sixtyThree - stepBudget) * sampleMs - rate.step.attack63) <= sampleMs);
    CHECK (std::abs ((*attack.ninety - stepBudget) * sampleMs - rate.step.attack90) <= sampleMs);

    // And down, for Hold and Release, from when the detector meets the step down: Lookahead before the listener does.
    const int detectorMeetsIt = stepBudget - static_cast<int> (std::lround (response.lookaheadMs * rate.sampleRate / 1000.0));
    const auto release = test::crossings (reductionAfterStep (response, rate.sampleRate, stepBudget, loud, quiet, 2.0),
                                          response.gainReductionDb,
                                          0.0,
                                          static_cast<std::size_t> (detectorMeetsIt));
    REQUIRE (release.ninety);
    CHECK (std::abs (release.held * sampleMs - rate.step.hold) <= sampleMs);
    CHECK (std::abs ((*release.sixtyThree - release.held) * sampleMs - rate.step.release63) <= sampleMs);
    CHECK (std::abs ((*release.ninety - release.held) * sampleMs - rate.step.release90) <= sampleMs);
}

TEST_CASE ("Lookahead never allocates once prepared, delayed or not, while it glides")
{
    const auto main = ramps (2, runSamples);
    auto audio = main;
    std::vector<const float*> mainPointers { main[0].data(), main[1].data() };
    std::vector<float*> audioPointers { audio[0].data(), audio[1].data() };
    DetectionStage detection;
    detection.prepare (sampleRate, 2, runSamples);
    LookaheadStage lookahead;
    lookahead.prepare (sampleRate, 2, runSamples, budget);
    lookahead.setLookahead (0.0, true);

    test::AllocationGuard guard;
    for (int run = 0; run < 256; ++run)
    {
        if (run % 64 == 0)
            lookahead.setLookahead (run % 128 == 0 ? msOf (budget) : 0.0, false);
        lookahead.startRun();
        const int channels = run % 5 == 0 ? 1 : 2;
        const auto detected = detection.process ({ mainPointers.data(), channels, runSamples }, nullptr);
        lookahead.process (detected, { audioPointers.data(), channels, runSamples }, run % 3 != 0);
    }
    CHECK (guard.allocations() == 0);
}
