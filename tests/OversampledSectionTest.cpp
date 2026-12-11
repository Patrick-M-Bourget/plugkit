// What an OversampledSection does with a nonlinear stage, ported from comp1's tests/engine/OversamplingTest.cpp
// (comp1 at fb13add), whose Engine-level checks hold of the section alone: its delay is the section's length whatever
// the factor and the stage, a stage adding nothing leaves a plain delay bit for bit (across an Oversampling change
// too), the output is the same however the host cuts the audio, Zero Latency's write() keeps the delay fed, and
// nothing allocates once prepared. The stages here are the simplest: one adding nothing, one whose residual is
// silence, and one whose residual is the signal itself, so the section doubles it.

#include "plugkit/AudioBlock.h"
#include "plugkit/OversampledSection.h"
#include "plugkit/Oversampler.h"
#include "plugkit/Oversampling.h"
#include "plugkit/RunGrid.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace plugkit;

namespace
{

// comp1's section: oversamplingSectionSamples (64) and ModeFade's fadeMs (10 ms).
constexpr int sectionSamples = 64;
constexpr double fadeMs = 10.0;
constexpr int maxPiece = 64;

// The stage a test runs: adding nothing, a residual of silence, or the signal itself as its residual.
enum class Stage
{
    none,
    silence,
    doubling,
};

// Runs audio through section in place, in pieces of the sizes given in turn, each cut again at the run grid's
// boundaries, where startRun() is called. With zeroLatencyUntil, the samples before it go to write() instead, as a
// plugin's Zero Latency path feeds the section. At changeAt, the Oversampling changes to changeTo.
void run (OversampledSection& section,
          test::Channels& audio,
          Stage stage,
          const std::vector<int>& cuts,
          int zeroLatencyUntil = 0,
          int changeAt = -1,
          Oversampling changeTo = Oversampling::x1)
{
    const int numChannels = static_cast<int> (audio.size());
    const int numSamples = static_cast<int> (audio.front().size());
    // At most two channels, on the stack: run() allocates nothing of its own, for the allocation test.
    std::array<float*, 2> pointers {};
    std::array<const float*, 2> taken {};
    const auto residual = [stage] (ConstAudioBlock host, double* const* oversampled, int factor) {
        if (stage == Stage::none)
            return false;
        for (int ch = 0; ch < host.numChannels; ++ch)
            if (stage == Stage::silence)
                std::fill_n (oversampled[ch], host.numSamples * factor, 0.0);
        // doubling: the oversampled signal is its own residual, left as it is.
        return true;
    };
    for (int start = 0, c = 0; start < numSamples; ++c)
    {
        const int end = std::min (start + cuts[static_cast<std::size_t> (c) % cuts.size()], numSamples);
        while (start < end)
        {
            if (start % runSamples == 0)
            {
                if (start == changeAt)
                    section.setOversampling (changeTo, false);
                section.startRun();
            }
            int count = std::min (end - start, runSamples - start % runSamples);
            if (start < zeroLatencyUntil)
                count = std::min (count, zeroLatencyUntil - start);
            count = std::min (count, maxPiece);
            for (int ch = 0; ch < numChannels; ++ch)
                pointers[static_cast<std::size_t> (ch)] = audio[static_cast<std::size_t> (ch)].data() + start;
            if (start < zeroLatencyUntil)
            {
                std::copy (pointers.begin(), pointers.end(), taken.begin());
                section.write ({ taken.data(), numChannels, count });
                for (int ch = 0; ch < numChannels; ++ch)
                    std::fill_n (pointers[static_cast<std::size_t> (ch)], count, 0.0f);
            }
            else
                section.process ({ pointers.data(), numChannels, count }, stage != Stage::none, residual);
            start += count;
        }
    }
}

OversampledSection prepared (double sampleRate, Oversampling oversampling, int numChannels = 2)
{
    OversampledSection section;
    section.prepare (sampleRate, numChannels, maxPiece, sectionSamples, fadeMs);
    section.setOversampling (oversampling, true);
    return section;
}

// Each sample rate with each Oversampling it allows.
struct Allowed
{
    double sampleRate;
    Oversampling oversampling;
};

std::vector<Allowed> allowed()
{
    std::vector<Allowed> all;
    for (const double sampleRate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        for (const auto oversampling : { Oversampling::x1, Oversampling::x2, Oversampling::x4, Oversampling::x8 })
            if (oversampling <= maxOversampling (sampleRate))
                all.push_back ({ sampleRate, oversampling });
    return all;
}

} // namespace

TEST_CASE ("comp1's 64-sample section holds every factor's filters, and delays by its length")
{
    for (const auto oversampling : { Oversampling::x1, Oversampling::x2, Oversampling::x4, Oversampling::x8 })
        CHECK (oversampling::pairDelaySamples (oversampling) <= sectionSamples);
    CHECK (prepared (48000.0, Oversampling::x4).delaySamples() == sectionSamples);
}

TEST_CASE ("With the stage adding nothing, or a residual of silence, the section is a plain delay of its length, bit for bit")
{
    const auto [sampleRate, oversampling] = GENERATE (from_range (allowed()));
    const auto stage = GENERATE (Stage::none, Stage::silence);
    const auto& cuts = GENERATE (std::vector<int> { 16 }, std::vector<int> { 1, 7, 16, 3 }, std::vector<int> { 64 });
    CAPTURE (sampleRate, factorOf (oversampling), static_cast<int> (stage), cuts);
    const auto input = test::noise (2, 1000);
    auto audio = input;
    auto section = prepared (sampleRate, oversampling);
    run (section, audio, stage, cuts);
    CHECK (audio == test::delayed (input, sectionSamples));
}

TEST_CASE ("At 1x, a stage's residual adds to the linear part sample for sample, delayed by the section's length")
{
    const auto input = test::noise (2, 1000);
    auto audio = input;
    auto section = prepared (48000.0, Oversampling::x1);
    run (section, audio, Stage::doubling, { 16 });
    auto expected = test::delayed (input, sectionSamples);
    for (auto& channel : expected)
        for (auto& sample : channel)
            sample = static_cast<float> (static_cast<double> (sample) + sample);
    CHECK (audio == expected);
}

TEST_CASE ("Oversampled, a stage's residual comes back at the section's length, whatever the factor")
{
    const auto [sampleRate, oversampling] = GENERATE (from_range (allowed()));
    CAPTURE (sampleRate, factorOf (oversampling));
    // A tone well inside the passband edge: a tenth of the host's Nyquist.
    const auto tone = test::sine (sampleRate / 20.0, -6.0, sampleRate, 2000);
    test::Channels audio { tone };
    auto section = prepared (sampleRate, oversampling, 1);
    run (section, audio, Stage::doubling, { 16 });
    double worst = 0.0;
    for (std::size_t n = 500; n < tone.size(); ++n)
        worst = std::max (worst, std::abs (audio[0][n] - 2.0 * tone[n - sectionSamples]));
    // Within the filters' passband ripple, 10^(-100/20) a stage each way.
    CHECK (worst < 1.0e-4);
}

TEST_CASE ("The section's output is the same however the audio is cut, across an Oversampling change too")
{
    const auto [sampleRate, oversampling] = GENERATE (from_range (allowed()));
    CAPTURE (sampleRate, factorOf (oversampling));
    const auto input = test::noise (2, 3000);
    const auto through = [&] (const std::vector<int>& cuts) {
        auto audio = input;
        auto section = prepared (sampleRate, Oversampling::x1);
        run (section, audio, Stage::doubling, cuts, 0, 800, oversampling);
        return audio;
    };
    const auto whole = through ({ 16 });
    CHECK (through ({ 1, 7, 16, 3 }) == whole);
    CHECK (through ({ 64, 5 }) == whole);
}

TEST_CASE ("With the stage adding nothing, an Oversampling change leaves the output as it is, bit for bit")
{
    const auto [sampleRate, oversampling] = GENERATE (from_range (allowed()));
    CAPTURE (sampleRate, factorOf (oversampling));
    const auto input = test::noise (2, 3000);
    auto audio = input;
    auto section = prepared (sampleRate, maxOversampling (sampleRate));
    run (section, audio, Stage::silence, { 1, 7, 16, 3 }, 0, 800, oversampling);
    CHECK (audio == test::delayed (input, sectionSamples));
}

TEST_CASE ("An Oversampling change fades the residual out and back in, and the linear part plays on throughout")
{
    const double sampleRate = 48000.0;
    const auto tone = test::sine (1000.0, -6.0, sampleRate, 6000);
    test::Channels audio { tone };
    auto section = prepared (sampleRate, Oversampling::x2, 1);
    run (section, audio, Stage::doubling, { 16 }, 0, 1600, Oversampling::x4);
    const auto fadeSamples = static_cast<std::size_t> (std::lround (fadeMs * sampleRate / 1000.0));
    // The residual's weight: whole before the change, faded out over fadeSamples, silent while the new filters settle
    // for a section, faded in again, and whole after.
    const auto weightAt = [&] (std::size_t n) {
        const double x = tone[n - sectionSamples];
        return x == 0.0 ? 1.0 : (audio[0][n] - x) / x;
    };
    double worstBefore = 0.0, worstAfter = 0.0, quietest = 1.0;
    for (std::size_t n = 1000; n < 1600; ++n)
        if (std::abs (tone[n - sectionSamples]) > 0.1)
            worstBefore = std::max (worstBefore, std::abs (weightAt (n) - 1.0));
    for (std::size_t n = 1600 + fadeSamples; n < 1600 + fadeSamples + sectionSamples; ++n)
        if (std::abs (tone[n - sectionSamples]) > 0.1)
            quietest = std::min (quietest, std::abs (weightAt (n)));
    for (std::size_t n = 1600 + 2 * fadeSamples + sectionSamples + 100; n < tone.size(); ++n)
        if (std::abs (tone[n - sectionSamples]) > 0.1)
            worstAfter = std::max (worstAfter, std::abs (weightAt (n) - 1.0));
    CHECK (worstBefore < 1.0e-3);
    CHECK (quietest < 1.0e-6);
    CHECK (worstAfter < 1.0e-3);
}

TEST_CASE ("Zero Latency's write() keeps the section's delay fed, so High Quality picks up the latest audio")
{
    const auto [sampleRate, oversampling] = GENERATE (from_range (allowed()));
    CAPTURE (sampleRate, factorOf (oversampling));
    const auto input = test::noise (2, 1000);
    auto audio = input;
    auto section = prepared (sampleRate, oversampling);
    run (section, audio, Stage::silence, { 1, 7, 16, 3 }, 400);
    const auto expected = test::delayed (input, sectionSamples);
    for (std::size_t ch = 0; ch < audio.size(); ++ch)
        CHECK (std::vector<float> (audio[ch].begin() + 400, audio[ch].end())
               == std::vector<float> (expected[ch].begin() + 400, expected[ch].end()));
}

TEST_CASE ("The section allocates nothing once prepared, at any Oversampling, nor across a change of it")
{
    const double sampleRate = 48000.0;
    auto section = prepared (sampleRate, Oversampling::x1);
    // The doubling stage's audio, from before the guard: test::noise allocates.
    auto audio = test::noise (2, 4000);
    const std::vector<int> cuts { 7, 16, 64 }, runs { 16 };
    test::AllocationGuard guard;
    run (section, audio, Stage::doubling, cuts, 300, 1000, Oversampling::x8);
    section.setOversampling (Oversampling::x2, true);
    run (section, audio, Stage::none, runs);
    CHECK (guard.allocations() == 0);
}
