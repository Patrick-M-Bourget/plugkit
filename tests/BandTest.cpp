// plugkit's Band (copied from eq1, listed in eq1#231) against the tests' Band model (BandModel.h): bit for bit at a
// steady Shape and through a glide, at every Stereo Placement; and BandEq, a run of Bands on the run grid, whatever the
// host's block sizes.

#include "BandModel.h"
#include "Measure.h"

#include "plugkit/Band.h"
#include "plugkit/BandEq.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <limits>
#include <vector>

using namespace plugkit;

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int length = 4096;

BandSettings bell (double frequency, double gain, double q, StereoPlacement placement = StereoPlacement::Stereo)
{
    return { .inUse = true, .shape = Shape::Bell, .frequency = frequency, .gain = gain, .q = q, .placement = placement };
}

std::vector<float*> pointers (std::vector<std::vector<float>>& signal)
{
    std::vector<float*> result;
    for (auto& channel : signal)
        result.push_back (channel.data());
    return result;
}

// Runs signal through band in blocks of blockSize (the last one shorter), counting the grid's runs as BandEq does.
void runBand (Band& band, std::vector<std::vector<float>>& signal, size_t from, size_t to, std::uint64_t& run, int& position, int blockSize)
{
    auto channels = pointers (signal);
    std::vector<float*> piece (channels.size());
    for (size_t start = from; start < to;)
    {
        const int count = std::min ({ runSamples - position, blockSize, static_cast<int> (to - start) });
        for (size_t ch = 0; ch < channels.size(); ++ch)
            piece[ch] = channels[ch] + start;
        band.process (piece.data(), static_cast<int> (piece.size()), run, position, count);
        start += static_cast<size_t> (count);
        position += count;
        if (position == runSamples)
        {
            position = 0;
            ++run;
        }
    }
}
} // namespace

TEST_CASE ("Silent slots keep their live gain clock across a partial run")
{
    Band regular, sparse;
    auto settings = bell (1000.0, 1.0, 1.0);
    settings.bypass = true;
    for (auto* band : { &regular, &sparse })
    {
        band->prepare (sampleRate, 1);
        band->setSettings (bell (1000.0, 1.0, 1.0), true);
        band->setSettings (settings, false);
    }

    // Keep the gain moving until the bypass fade has finished. Once silent, the
    // slot still interpolates its last gain endpoints by the host's grid position.
    auto input = test::noise (1, length * 2, 47);
    auto skipped = input;
    std::uint64_t run = 0, otherRun = 0;
    int position = 0, otherPosition = 0;
    size_t start = 0;
    for (; start < input[0].size() - 64; start += runSamples)
    {
        if (sparse.skipIfSilent (run, position, 0))
            break;
        for (auto* band : { &regular, &sparse })
            band->setDynamicOffset (run % 2 == 0 ? 2.0 : -2.0);
        runBand (regular, input, start, start + runSamples, run, position, runSamples);
        runBand (sparse, skipped, start, start + runSamples, otherRun, otherPosition, runSamples);
    }
    REQUIRE (start > 0);
    REQUIRE (start < input[0].size() - 64);
    for (const auto count : { 5, 3, 8, 37 })
    {
        REQUIRE (sparse.skipIfSilent (run, position, count));
        runBand (regular, input, start, start + static_cast<size_t> (count), run, position, runSamples);
        start += static_cast<size_t> (count);
        CHECK (regular.liveGainDb() == sparse.liveGainDb());
    }
    CHECK (skipped == input);
}

TEST_CASE ("Band plays as the Band model does, bit for bit, steady and through a glide, at every Stereo Placement")
{
    const auto placement = GENERATE (StereoPlacement::Stereo, StereoPlacement::Left, StereoPlacement::Right, StereoPlacement::Mid,
                                     StereoPlacement::Side);
    const int blockSize = GENERATE (16, 7, 512);
    CAPTURE (static_cast<int> (placement), blockSize);
    auto signal = test::noise (2, length, 7);
    auto expected = signal;

    test::BandModel model (sampleRate, 2, placement);
    model.setShape (test::bellBand (1000.0, 12.0, 1.0));
    model.process (expected, 0, length / 2);
    model.setShape (test::bellBand (3000.0, -6.0, 2.0));
    model.process (expected, length / 2, length / 2);

    Band band;
    band.prepare (sampleRate, 2);
    band.setSettings (bell (1000.0, 12.0, 1.0, placement), true);
    std::uint64_t run = 0;
    int position = 0;
    runBand (band, signal, 0, length / 2, run, position, blockSize);
    band.setSettings (bell (3000.0, -6.0, 2.0, placement), false);
    runBand (band, signal, length / 2, length, run, position, blockSize);

    for (size_t ch = 0; ch < 2; ++ch)
        for (size_t i = 0; i < static_cast<size_t> (length); ++i)
        {
            CAPTURE (ch, i);
            REQUIRE (signal[ch][i] == expected[ch][i]);
        }
}

TEST_CASE ("BandEq runs its Bands in series on the run grid: the same output whatever the block sizes")
{
    const auto play = [] (int blockSize) {
        BandEq<6> eq;
        eq.prepare (sampleRate, 2);
        eq.setSettings (0, { .inUse = true, .shape = Shape::LowCut, .frequency = 80.0, .q = 0.7, .slope = 24.0 }, true);
        eq.setSettings (3, bell (2500.0, 4.0, 1.5)); // fades in, a silent Band
        eq.setSettings (5, { .inUse = true, .shape = Shape::HighShelf, .frequency = 8000.0, .gain = -6.0, .q = 0.7 }, true);
        auto signal = test::noise (2, length, 3);
        auto channels = pointers (signal);
        for (int start = 0; start < length; start += blockSize)
        {
            std::vector<float*> block { channels[0] + start, channels[1] + start };
            eq.process (block.data(), 2, std::min (blockSize, length - start));
        }
        return signal;
    };
    const auto reference = play (16);
    for (const int blockSize : { 1, 13, 100, 1024 })
    {
        CAPTURE (blockSize);
        // The Bell fades in over many runs: the grid, not the blocks, sets where its filter moves.
        REQUIRE (play (blockSize) == reference);
    }
    // An EQ with every Band out of use passes the signal untouched.
    BandEq<6> flat;
    flat.prepare (sampleRate, 2);
    auto signal = test::noise (2, length, 5);
    const auto dry = signal;
    auto channels = pointers (signal);
    flat.process (channels.data(), 2, length);
    CHECK (signal == dry);
}

TEST_CASE ("BandEq: a Band Bypassed fades to exactly the input, and a non-finite sample plays as 0 and passes")
{
    BandEq<2> eq;
    eq.prepare (sampleRate, 1);
    eq.setSettings (0, bell (1000.0, 12.0, 1.0), true);
    auto signal = test::noise (1, length, 9);
    auto channels = pointers (signal);
    eq.process (channels.data(), 1, length);

    auto bypassed = bell (1000.0, 12.0, 1.0);
    bypassed.bypass = true;
    eq.setSettings (0, bypassed);
    auto fading = test::noise (1, 48000, 10);
    auto fadingChannels = pointers (fading);
    eq.process (fadingChannels.data(), 1, 48000);
    auto after = test::noise (1, length, 11);
    const auto dry = after;
    auto afterChannels = pointers (after);
    eq.process (afterChannels.data(), 1, length);
    CHECK (after == dry);

    eq.setSettings (0, bell (1000.0, 12.0, 1.0), true);
    auto bad = test::noise (1, 64, 12);
    bad[0][5] = std::numeric_limits<float>::quiet_NaN();
    auto badChannels = pointers (bad);
    eq.process (badChannels.data(), 1, 64);
    for (const float sample : bad[0])
        CHECK (std::isfinite (sample));
    auto later = test::noise (1, 256, 13);
    auto laterChannels = pointers (later);
    eq.process (laterChannels.data(), 1, 256);
    for (const float sample : later[0])
        CHECK (std::isfinite (sample));
}

TEST_CASE ("Band Live Gain reads a snapped Gain at once and is held to 30 dB either way, with its dynamic offset")
{
    Band band;
    band.prepare (sampleRate, 2);
    band.setSettings (bell (1000.0, 6.0, 1.0), true);
    CHECK (band.liveGainDb() == 6.0);

    band.setSettings (bell (1000.0, 40.0, 1.0), true);
    CHECK (band.liveGainDb() == 30.0);
    band.setSettings (bell (1000.0, -40.0, 1.0), true);
    CHECK (band.liveGainDb() == -30.0);

    band.setSettings (bell (1000.0, 20.0, 1.0), true);
    band.setDynamicOffset (15.0);
    auto signal = test::noise (2, runSamples, 1);
    auto channels = pointers (signal);
    band.process (channels.data(), 2, 0, 0, runSamples);
    CHECK (band.liveGainDb() == 30.0);

    band.setDynamicOffset (-60.0);
    band.process (channels.data(), 2, 1, 0, runSamples);
    CHECK (band.liveGainDb() == -30.0);
}

TEST_CASE ("Band Live Gain moves linearly over the run after a dynamic offset, and prepare() drops the offset")
{
    Band band;
    band.prepare (sampleRate, 2);
    band.setSettings (bell (1000.0, 6.0, 1.0), true);
    band.setDynamicOffset (-4.0);
    auto signal = test::noise (2, runSamples, 1);
    auto channels = pointers (signal);
    band.process (channels.data(), 2, 0, 0, 8);
    CHECK (band.liveGainDb() == 4.0);
    band.process (channels.data(), 2, 0, 8, 8);
    CHECK (band.liveGainDb() == 2.0);
    band.process (channels.data(), 2, 1, 0, runSamples);
    CHECK (band.liveGainDb() == 2.0);

    band.prepare (sampleRate, 2);
    band.setSettings (bell (1000.0, 6.0, 1.0), true);
    CHECK (band.liveGainDb() == 6.0);
}

TEST_CASE ("BandEq grid and bands: prepare() restarts the grid, so a part-run before it changes nothing")
{
    BandEq<2> a;
    a.prepare (48000.0, 2);
    auto part = test::noise (2, 5, 31);
    auto partChannels = pointers (part);
    a.process (partChannels.data(), 2, 5); // every Band out of use: the grid now stands at 5
    a.prepare (48000.0, 2);

    BandEq<2> b;
    b.prepare (48000.0, 2);

    const auto noise = test::noise (2, 320, 21);
    auto signalA = noise;
    auto signalB = noise;
    auto channelsA = pointers (signalA);
    auto channelsB = pointers (signalB);
    a.setSettings (0, bell (1000.0, 6.0, 1.0), true);
    a.process (channelsA.data(), 2, 64);
    a.setSettings (0, bell (3000.0, -6.0, 2.0)); // a glide
    a.process (channelsA.data(), 2, 256);
    b.setSettings (0, bell (1000.0, 6.0, 1.0), true);
    b.process (channelsB.data(), 2, 64);
    b.setSettings (0, bell (3000.0, -6.0, 2.0)); // a glide
    b.process (channelsB.data(), 2, 256);

    REQUIRE (signalA == signalB);
}

TEST_CASE ("BandEq grid and bands: band (index) reaches that Band, through a const EQ too")
{
    BandEq<3> eq;
    eq.prepare (48000.0, 1);
    eq.setSettings (0, bell (1000.0, 6.0, 1.0), true); // snapped Bell Gain 6 on Band 0
    eq.setSettings (2, bell (500.0, -3.0, 1.0), true); // snapped Bell (500 Hz, -3 dB, Q 1) on Band 2
    // Band 1 left out of use.
    eq.band (2).setDynamicOffset (-4.0);
    auto signal = test::noise (1, 16, 23);
    auto channels = pointers (signal);
    eq.process (channels.data(), 1, 16); // one whole run
    const auto& constEq = eq;
    CHECK (eq.band (0).liveGainDb() == 6.0);
    CHECK (eq.band (2).liveGainDb() == -7.0);
    CHECK (constEq.band (2).liveGainDb() == -7.0);
    CHECK (constEq.band (0).liveGainDb() == 6.0);
    STATIC_REQUIRE (BandEq<3>::numBands == 3);
}
