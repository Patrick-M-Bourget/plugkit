// The reverb tank (ReverbTank.h): its lines are different primes; its RT60, read off an impulse response, is the one
// set within 10% at every sample rate a plugin runs at; every setting decays, to under -120 dBFS within twice its
// longest band's RT60 at the longest Decay (and one pass of its longest line more at the shortest); High Decay x0.5 halves the high band's RT60 and Low Decay x2 doubles the
// low band's; lossless holds a tail's level over 30 s; turning Decay, Size, the multipliers and Tone doesn't click; a
// stage in the feedback at share 0 leaves the tank bit for bit as it was; and nothing allocates once it is prepared.
//
// Unless a test says otherwise, the tank runs at its defaults: Size 1 with lines from 29 to 83 ms, no modulation, no
// high cut and both multipliers at 1.

#include "plugkit/ReverbTank.h"
#include "plugkit/Svf.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Decay.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <numeric>
#include <vector>

using namespace plugkit;

namespace
{
// The rates a plugin runs at. Measure.h names no shared list, so the tank's tests name the six a host offers.
constexpr double sampleRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

// Runs a stereo audio through the tank in place, in blocks of 512.
void run (ReverbTank& tank, test::Channels& audio)
{
    test::processInBlocks (
        [&] (float* const* channels, int numChannels, int numSamples) {
            tank.process ({ channels, numChannels, numSamples }, { channels, numChannels, numSamples });
        },
        audio);
}

// The tank's response on the left to a unit impulse on the left, seconds long.
std::vector<float> impulseResponse (ReverbTank& tank, double sampleRate, double seconds)
{
    test::Channels audio (2, std::vector<float> (static_cast<std::size_t> (seconds * sampleRate)));
    audio[0][0] = 1.0f;
    run (tank, audio);
    return audio[0];
}

// A response through a band: two second-order high-passes at low and two low-passes at high (Butterworth SVFs), so
// the band's edges fall at 24 dB an octave.
std::vector<float> band (const std::vector<float>& response, double low, double high, double sampleRate)
{
    const auto highPass = svf (SvfShape::highPass, low, 0.7071, 0.0, sampleRate);
    const auto lowPass = svf (SvfShape::lowPass, high, 0.7071, 0.0, sampleRate);
    SvfState a, b, c, d;
    std::vector<float> out (response.size());
    for (std::size_t n = 0; n < response.size(); ++n)
        out[n] = static_cast<float> (d.process (lowPass, c.process (lowPass, b.process (highPass, a.process (highPass, static_cast<double> (response[n]))))));
    return out;
}

double rmsDb (const std::vector<float>& samples, std::size_t from, std::size_t count) { return test::rmsDb (samples.data() + from, static_cast<int> (count)); }
} // namespace

TEST_CASE ("A reverb tank's lines are different primes, so no two share a period", "[reverb]")
{
    for (const double sampleRate : sampleRates)
        for (const double size : { 0.5, 1.0, 2.0, 4.0 })
        {
            ReverbTank tank;
            tank.setSize (size);
            tank.prepare (sampleRate, 2);
            INFO ("fs " << sampleRate << ", Size " << size);
            for (int i = 0; i < reverbTankLines; ++i)
            {
                const auto length = static_cast<long> (tank.lineSamples (i));
                CHECK (static_cast<double> (length) == tank.lineSamples (i));
                CHECK (isPrime (length));
                if (i > 0)
                    CHECK (tank.lineSamples (i) > tank.lineSamples (i - 1));
            }
            // At the Size asked for, unless it runs past what was allocated (Size 4: 0.33 s against 0.4 s).
            CHECK (tank.lineSamples (reverbTankLines - 1) <= defaultMaxTankLineSeconds * sampleRate);
            CHECK (std::abs (tank.lineSamples (0) / (defaultTankShortestSeconds * size * sampleRate) - 1.0) < 0.01);
        }
}

// At the ends of Size, not the middle: 0.001 floors at the 0.01 Size floor, and 10 runs into the longest line's
// cap, so the lines stay different primes all the same.
TEST_CASE ("A reverb tank keeps its lines different primes at the ends of Size", "[reverb]")
{
    ReverbTank tank;
    tank.prepare (48000.0, 2);

    CHECK (! isPrime (-3L));
    CHECK (! isPrime (0L));
    CHECK (! isPrime (1L));
    CHECK (! isPrime (9L));
    CHECK (! isPrime (25L));
    CHECK (isPrime (2L));
    CHECK (isPrime (3L));
    CHECK (isPrime (29L));
    CHECK (primeAtOrAbove (-5L) == 2L);
    CHECK (primeAtOrAbove (24L) == 29L);
    CHECK (primeAtOrAbove (29L) == 29L);

    tank.setSize (0.001);
    CHECK (tank.getSize() == 0.01);
    const std::array<double, reverbTankLines> small { 17, 19, 23, 29, 31, 37, 41, 43 };
    for (int i = 0; i < reverbTankLines; ++i)
        CHECK (tank.lineSamples (i) == small[i]);

    tank.setSize (10.0);
    CHECK (tank.getSize() == 10.0);
    const std::array<double, reverbTankLines> large { 13921, 16183, 18181, 18191, 18199, 18211, 18217, 18223 };
    for (int i = 0; i < reverbTankLines; ++i)
        CHECK (tank.lineSamples (i) == large[i]);
}

TEST_CASE ("A reverb tank's RT60 is the Decay set, within 10%, at every sample rate", "[reverb]")
{
    for (const double sampleRate : sampleRates)
        for (const double decay : { 0.5, 2.4, 8.0 })
        {
            ReverbTank tank;
            tank.setDecay (decay);
            tank.prepare (sampleRate, 2);
            const double measured = test::rt60 (impulseResponse (tank, sampleRate, decay + 0.2), sampleRate);
            INFO ("fs " << sampleRate << ", Decay " << decay << " s: RT60 " << measured << " s");
            CHECK (std::abs (measured / decay - 1.0) < 0.1);
        }

    // With the lines' reads wobbling 2 ms at 0.6 Hz and at Size 1.5, the loss still follows each line's length.
    ReverbTank tank;
    tank.setDecay (2.4);
    tank.setSize (1.5);
    tank.setModulation (2.0);
    tank.prepare (48000.0, 2);
    const double measured = test::rt60 (impulseResponse (tank, 48000.0, 2.6), 48000.0);
    INFO ("modulated: RT60 " << measured << " s");
    CHECK (std::abs (measured / 2.4 - 1.0) < 0.1);
}

TEST_CASE ("A reverb tank decays at every setting", "[reverb]")
{
    SECTION ("At the longest Decay, under -120 dBFS within twice its longest band's RT60")
    {
        struct Setting
        {
            double low, high, highCut, size, modulationMs;
        };
        for (const Setting setting : { Setting { 1.0, 1.0, 0.0, 1.0, 0.0 }, Setting { 2.0, 0.2, 1000.0, 2.0, 4.0 }, Setting { 0.5, 1.0, 20000.0, 0.5, 2.0 } })
        {
            constexpr double sampleRate = 44100.0;
            ReverbTank tank;
            tank.setDecay (20.0);
            tank.setDecayMultipliers (setting.low, setting.high);
            tank.setHighCut (setting.highCut);
            tank.setSize (setting.size);
            tank.setModulation (setting.modulationMs);
            tank.prepare (sampleRate, 2);
            const double longestRt60 = std::max (tank.getDecay(), tank.lowDecaySeconds());
            test::Channels audio (2, std::vector<float> (static_cast<std::size_t> (2.2 * longestRt60 * sampleRate)));
            audio[0][0] = audio[1][0] = 1.0f;
            run (tank, audio);
            INFO ("Low x" << setting.low << ", High x" << setting.high << ", Tone " << setting.highCut << " Hz, Size " << setting.size
                          << ", modulation " << setting.modulationMs << " ms");
            CHECK (static_cast<double> (test::silentFrom (audio)) <= 2.0 * longestRt60 * sampleRate);
            // And it only falls: each quarter of an RT60 quieter than the one before.
            const auto quarter = static_cast<std::size_t> (0.25 * longestRt60 * sampleRate);
            for (std::size_t from = quarter; from + quarter <= audio[0].size(); from += quarter)
                CHECK (rmsDb (audio[0], from, quarter) < rmsDb (audio[0], from - quarter, quarter));
        }
    }

    // At a short Decay a pass of the longest line is a large part of the RT60, and the loss comes a pass at a time, so
    // the bound allows one pass more.
    SECTION ("At the shortest Decay, every extreme of the other settings, after a full-scale noise burst")
    {
        constexpr double sampleRate = 48000.0;
        for (const double low : { minTankLowMultiplier, maxTankLowMultiplier })
            for (const double high : { minTankHighMultiplier, maxTankHighMultiplier })
                for (const double size : { 0.5, 2.0 })
                    for (const double modulationMs : { 0.0, maxTankModulationMs })
                        for (const double highCut : { 0.0, 1000.0 })
                        {
                            ReverbTank tank;
                            tank.setDecay (0.2);
                            tank.setDecayMultipliers (low, high);
                            tank.setHighCut (highCut);
                            tank.setSize (size);
                            tank.setModulation (modulationMs);
                            tank.prepare (sampleRate, 2);
                            const double longestRt60 = std::max (tank.getDecay(), tank.lowDecaySeconds());
                            auto audio = test::tailScene (2, sampleRate, 0.1, 2.0 * longestRt60 + 0.5);
                            const auto burst = static_cast<std::size_t> (0.1 * sampleRate);
                            run (tank, audio);
                            INFO ("Low x" << low << ", High x" << high << ", Tone " << highCut << " Hz, Size " << size << ", modulation "
                                          << modulationMs << " ms");
                            CHECK (static_cast<double> (test::silentFrom (audio))
                                   <= static_cast<double> (burst) + 2.0 * longestRt60 * sampleRate + tank.lineSamples (reverbTankLines - 1));
                        }
    }
}

TEST_CASE ("A reverb tank's High Decay x0.5 halves the high band's RT60, and Low Decay x2 doubles the low band's", "[reverb]")
{
    // At 96 kHz, where the band-limiting SVFs are exact over the high band (12 to 24 kHz, well under Nyquist). The
    // mid band is 500 Hz to 1 kHz and the low band 40 to 80 Hz, each an octave clear of the crossovers (250 Hz and
    // 4 kHz). A first-order shelf reaches its full gain only far from its corner, so the low band reads a little under
    // double.
    constexpr double sampleRate = 96000.0;
    constexpr double decay = 2.4;
    const auto bandRt60s = [&] (double low, double high)
    {
        ReverbTank tank;
        tank.setDecay (decay);
        tank.setDecayMultipliers (low, high);
        tank.prepare (sampleRate, 2);
        const auto response = impulseResponse (tank, sampleRate, decay * std::max (low, 1.0) + 0.5);
        return std::array { test::rt60 (band (response, 40.0, 80.0, sampleRate), sampleRate),
                            test::rt60 (band (response, 500.0, 1000.0, sampleRate), sampleRate),
                            test::rt60 (band (response, 12000.0, 24000.0, sampleRate), sampleRate) };
    };

    const auto even = bandRt60s (1.0, 1.0);
    INFO ("multipliers 1: low " << even[0] << " s, mid " << even[1] << " s, high " << even[2] << " s");
    CHECK (std::abs (even[1] / decay - 1.0) < 0.1);
    CHECK (std::abs (even[2] / even[1] - 1.0) < 0.1);
    CHECK (std::abs (even[0] / even[1] - 1.0) < 0.1);

    const auto shaped = bandRt60s (2.0, 0.5);
    INFO ("Low x2, High x0.5: low " << shaped[0] << " s, mid " << shaped[1] << " s, high " << shaped[2] << " s");
    CHECK (std::abs (shaped[1] / decay - 1.0) < 0.1);
    CHECK (std::abs (shaped[2] / shaped[1] / 0.5 - 1.0) < 0.1);
    CHECK (shaped[0] / shaped[1] > 1.7);
    CHECK (shaped[0] / shaped[1] < 2.1);
}

// The multipliers clamp to their ranges, the Decay floors at 1 ms, and the tail is written out exactly: 1.2 times
// the longest band's RT60 plus the longest line.
TEST_CASE ("A reverb tank keeps its Decay settings in range and reports its tail", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    ReverbTank tank;
    tank.prepare (sampleRate, 2);

    tank.setDecay (1.0e-6);
    CHECK (tank.getDecay() == 1.0e-3);

    tank.setDecay (3.0);
    tank.setDecayMultipliers (10.0, 0.01);
    CHECK (std::abs (tank.lowDecaySeconds() - 3.0 * maxTankLowMultiplier) < 1.0e-9);
    CHECK (std::abs (tank.highDecaySeconds() - 3.0 * minTankHighMultiplier) < 1.0e-9);
    tank.setDecayMultipliers (0.01, 2.0);
    CHECK (std::abs (tank.lowDecaySeconds() - 3.0 * minTankLowMultiplier) < 1.0e-9);
    CHECK (std::abs (tank.highDecaySeconds() - 3.0 * maxTankHighMultiplier) < 1.0e-9);

    ReverbTank tail;
    tail.prepare (sampleRate, 2);
    CHECK (std::abs (tail.tailSeconds() - 2.4831041666666667) < 1.0e-9);
    tail.setDecay (3.0);
    tail.setDecayMultipliers (4.0, 1.0);
    CHECK (std::abs (tail.tailSeconds() - 14.483104166666665) < 1.0e-9);
    tail.setDecayMultipliers (0.5, 1.0);
    CHECK (std::abs (tail.tailSeconds() - 3.6831041666666664) < 1.0e-9);

    tail.setLossless (true);
    CHECK (tail.isLossless());
    CHECK (std::isinf (tail.tailSeconds()));
    tail.setLossless (false);
    CHECK (! tail.isLossless());
    CHECK (std::abs (tail.tailSeconds() - 3.6831041666666664) < 1.0e-9);
}

TEST_CASE ("A lossless reverb tank holds a tail's level within 0.5 dB over 30 s", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    const auto second = static_cast<std::size_t> (sampleRate);
    for (const double modulationMs : { 0.0, 2.0 })
        for (const bool fromTheStart : { true, false })
        {
            // Damping that lossless must take away: a short Decay, both multipliers off 1 and a dark Tone.
            ReverbTank tank;
            tank.setDecay (1.0);
            tank.setDecayMultipliers (0.5, 0.2);
            tank.setHighCut (2000.0);
            tank.setModulation (modulationMs);
            tank.setLossless (fromTheStart);
            tank.prepare (sampleRate, 2);
            auto audio = test::tailScene (2, sampleRate, 0.5, 31.0);
            if (! fromTheStart)
            {
                // Switched on while the burst plays, gliding in.
                auto first = test::Channels { std::vector<float> (audio[0].begin(), audio[0].begin() + 12000),
                                              std::vector<float> (audio[1].begin(), audio[1].begin() + 12000) };
                run (tank, first);
                tank.setLossless (true);
                for (auto& channel : audio)
                    channel.erase (channel.begin(), channel.begin() + 12000);
            }
            run (tank, audio);
            INFO ("modulation " << modulationMs << " ms, lossless " << (fromTheStart ? "from the start" : "switched on"));
            for (std::size_t ch = 0; ch < 2; ++ch)
            {
                const double reference = rmsDb (audio[ch], second, second);
                for (std::size_t from = 2 * second; from + second <= audio[ch].size(); from += second)
                {
                    INFO ("channel " << ch << ", second " << from / second);
                    CHECK (std::abs (rmsDb (audio[ch], from, second) - reference) < 0.5);
                }
            }
        }
}

TEST_CASE ("Turning a reverb tank's Decay, Size, multipliers and Tone doesn't click", "[reverb]")
{
    // A steady tone through the tank, then every setting turned at once: its output stays as smooth as a sine.
    constexpr double sampleRate = 48000.0;
    constexpr double frequency = 440.0;
    for (const double modulationMs : { 0.0, 1.0 })
    {
        ReverbTank tank;
        tank.setDecay (0.5);
        tank.setModulation (modulationMs);
        tank.prepare (sampleRate, 2);
        const auto tone = test::sine (frequency, -12.0, sampleRate, static_cast<int> (4.0 * sampleRate));
        const auto change = static_cast<std::ptrdiff_t> (3.0 * sampleRate);
        test::Channels before { { tone.begin(), tone.begin() + change }, { tone.begin(), tone.begin() + change } };
        test::Channels after { { tone.begin() + change, tone.end() }, { tone.begin() + change, tone.end() } };
        run (tank, before);
        tank.setDecay (4.0);
        tank.setSize (1.6);
        tank.setDecayMultipliers (2.0, 0.3);
        tank.setHighCut (3000.0);
        run (tank, after);
        for (std::size_t ch = 0; ch < 2; ++ch)
            before[ch].insert (before[ch].end(), after[ch].begin(), after[ch].end());
        INFO ("modulation " << modulationMs << " ms");
        CHECK (test::discontinuity (before, frequency, sampleRate, static_cast<std::size_t> (change) - 4800) < test::clickLimit);
    }
}

TEST_CASE ("Sweeping a reverb tank's line lengths from a small room's to a hall's and back over 2 s doesn't click", "[reverb]")
{
    // A stepless Space: the lines glide to each new length with fractional reads, so a sweep sounds like the room
    // growing. A steady tone through it, the lengths moved a block at a time.
    constexpr double sampleRate = 48000.0;
    constexpr double frequency = 440.0;
    for (const double modulationMs : { 0.0, 1.0 })
    {
        ReverbTank tank;
        tank.setDecay (1.5);
        tank.setModulation (modulationMs);
        tank.setLengths (0.0071, 0.031);
        tank.prepare (sampleRate, 2);
        const int length = static_cast<int> (4.5 * sampleRate);
        const auto tone = test::sine (frequency, -12.0, sampleRate, length);
        test::Channels audio { tone, tone };
        std::vector<float*> pointers (2);
        const int block = 256;
        for (int start = 0; start < length; start += block)
        {
            // 0 to 1 over 2 s from 1.5 s, then straight back at 3.5 s.
            const double t = start / sampleRate;
            const double share = t < 3.5 ? std::clamp ((t - 1.5) / 2.0, 0.0, 1.0) : 0.0;
            tank.setLengths (0.0071 + share * (0.029 - 0.0071), 0.031 + share * (0.083 - 0.031));
            const int count = std::min (block, length - start);
            pointers = { audio[0].data() + start, audio[1].data() + start };
            tank.process (ConstAudioBlock { pointers.data(), 2, count }, AudioBlock { pointers.data(), 2, count });
        }
        INFO ("modulation " << modulationMs << " ms");
        CHECK (test::discontinuity (audio, frequency, sampleRate, static_cast<std::size_t> (1.4 * sampleRate)) < test::clickLimit);
    }
}

TEST_CASE ("A stage in a reverb tank's feedback at share 0 leaves it bit for bit as with no stage", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    const auto make = []
    {
        ReverbTank tank;
        tank.setDecay (3.0);
        tank.setModulation (1.0);
        tank.setHighCut (8000.0);
        tank.prepare (sampleRate, 2);
        return tank;
    };
    // A stage that changes what it is handed a lot: it flips and boosts the left and swaps in the right's square.
    long calls = 0;
    const auto stage = [&calls] (float& left, float& right)
    {
        ++calls;
        const float l = left;
        left = -3.0f * right;
        right = l * l;
    };
    auto plain = make(), staged = make(), shared = make();
    CHECK (shared.feedbackStageSilent());
    shared.setFeedbackShare (0.5);
    CHECK_FALSE (shared.feedbackStageSilent());
    shared.snap();
    auto input = test::noise (2, 24000, 10);
    auto a = input, b = input, c = input;
    std::vector<float*> pa { a[0].data(), a[1].data() }, pb { b[0].data(), b[1].data() }, pc { c[0].data(), c[1].data() };
    plain.process ({ pa.data(), 2, 24000 }, { pa.data(), 2, 24000 });
    staged.process ({ pb.data(), 2, 24000 }, { pb.data(), 2, 24000 }, stage);
    CHECK (a == b);
    CHECK (calls == 24000);
    // And the stage reaches the tank once it has a share.
    shared.process ({ pc.data(), 2, 24000 }, { pc.data(), 2, 24000 }, stage);
    CHECK (a != c);

    // The stage output still contributes until the fade has completed.
    shared.setFeedbackShare (0.0);
    CHECK_FALSE (shared.feedbackStageSilent());
    shared.process ({ pc.data(), 2, 24000 }, { pc.data(), 2, 24000 }, stage);
    CHECK (shared.feedbackStageSilent());
}

// reset() silences the lines and the filters and restarts the modulation, keeping the settings, so a tank that has
// run and been reset sounds exactly like a fresh one. The copy, taken right after the reset, runs the second
// noise against a fresh tank; the reset tank itself runs zeros and comes out clean. The first noise is not a
// multiple of the 16 samples per run, so the reset lands partway through a run and restarts it.
TEST_CASE ("A reverb tank, once reset, plays as a freshly prepared one", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    const auto make = []
    {
        ReverbTank tank;
        tank.setDecay (3.0);
        tank.setDecayMultipliers (2.0, 0.5);
        tank.setHighCut (6000.0);
        tank.setModulation (1.0);
        tank.prepare (sampleRate, 2);
        return tank;
    };
    auto resetTank = make();
    auto first = test::noise (2, 24007, 20);
    std::vector<float*> pa { first[0].data(), first[1].data() };
    resetTank.process ({ pa.data(), 2, 24007 }, { pa.data(), 2, 24007 });
    resetTank.reset();
    auto resetCopy = resetTank;
    // The reset tank, run on its own, comes out all zeros: nothing is left of the first noise.
    auto zeros = test::Channels (2, std::vector<float> (4096, 0.0f));
    std::vector<float*> pz { zeros[0].data(), zeros[1].data() };
    resetTank.process ({ pz.data(), 2, 4096 }, { pz.data(), 2, 4096 });
    for (std::size_t ch = 0; ch < 2; ++ch)
        CHECK (zeros[ch] == std::vector<float> (4096, 0.0f));
    // The copy plays exactly as a fresh tank with the same settings does.
    auto second = test::noise (2, 24000, 21);
    auto fresh = make();
    auto copied = second, fromFresh = second;
    std::vector<float*> pc { copied[0].data(), copied[1].data() }, pf { fromFresh[0].data(), fromFresh[1].data() };
    resetCopy.process ({ pc.data(), 2, 24000 }, { pc.data(), 2, 24000 });
    fresh.process ({ pf.data(), 2, 24000 }, { pf.data(), 2, 24000 });
    CHECK (copied == fromFresh);
}

// A mono tank and a stereo tank, fed the same one channel, play it as the stereo left: an in of one channel feeds
// every line from its left, and a mono out writes only the left.
TEST_CASE ("A reverb tank, prepared mono, plays its stereo left with the same input", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    ReverbTank mono;
    mono.setDecay (3.0);
    mono.setModulation (1.0);
    mono.prepare (sampleRate, 1);
    ReverbTank stereo;
    stereo.setDecay (3.0);
    stereo.setModulation (1.0);
    stereo.prepare (sampleRate, 2);
    CHECK (mono.getNumChannels() == 1);
    auto channel = test::noise (1, 24000, 30);
    auto monoOut = test::Channels (1, std::vector<float> (24000, 0.0f));
    std::vector<float*> outPtrs { monoOut[0].data() };
    std::vector<float*> inPtrs { channel[0].data() };
    mono.process ({ inPtrs.data(), 1, 24000 }, { outPtrs.data(), 1, 24000 });
    auto stereoIn = test::Channels { channel[0], channel[0] };
    auto stereoOut = test::Channels (2, std::vector<float> (24000, 0.0f));
    std::vector<float*> stereoInPtrs { stereoIn[0].data(), stereoIn[1].data() };
    std::vector<float*> stereoOutPtrs { stereoOut[0].data(), stereoOut[1].data() };
    stereo.process ({ stereoInPtrs.data(), 2, 24000 }, { stereoOutPtrs.data(), 2, 24000 });
    CHECK (monoOut[0] == stereoOut[0]);
    // The left and the right are different sums: a tank that wrote the right sum to the left would still
    // match a mono in on the same channel, but the stereo tank's two channels would not differ.
    CHECK (stereoOut[0] != stereoOut[1]);
    // A stereo tank, fed a one-channel in and a one-channel out, writes the left too.
    ReverbTank stereoMonoIn;
    stereoMonoIn.setDecay (3.0);
    stereoMonoIn.setModulation (1.0);
    stereoMonoIn.prepare (sampleRate, 2);
    auto stereoMonoOut = test::Channels (1, std::vector<float> (24000, 0.0f));
    std::vector<float*> monoInPtrs { stereoIn[0].data() }, monoOutPtrs { stereoMonoOut[0].data() };
    stereoMonoIn.process ({ monoInPtrs.data(), 1, 24000 }, { monoOutPtrs.data(), 1, 24000 });
    CHECK (stereoMonoOut[0] == stereoOut[0]);
}

TEST_CASE ("A reverb tank allocates nothing once prepared", "[reverb][realtime]")
{
    ReverbTank tank;
    tank.prepare (192000.0, 2);
    auto audio = test::noise (2, 4096, 11);
    float* channels[] = { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    tank.setDecay (5.0);
    tank.setDecayMultipliers (1.5, 0.4);
    tank.setCrossovers (300.0, 5000.0);
    tank.setHighCut (6000.0);
    tank.setLengths (0.02, 0.1);
    tank.setSize (1.7);
    tank.setModulation (1.5, 0.3);
    tank.setFeedbackShare (0.4);
    tank.process ({ channels, 2, 4096 }, { channels, 2, 4096 }, [] (float& left, float& right) { std::swap (left, right); });
    tank.setLossless (true);
    tank.process ({ channels, 2, 4096 }, { channels, 2, 4096 });
    tank.snap();
    tank.reset();
    tank.process ({ channels, 1, 100 }, { channels, 1, 100 });
    CHECK (guard.allocations() == 0);
}

// Every setting beyond its range takes the nearest end: the share and the modulation depth clamp to their ends, the
// modulation rate floors at 0, and the shortest line at 1 ms. Each pair of tanks runs on the same block of noise.
TEST_CASE ("A reverb tank takes settings beyond their ranges as the nearest end", "[reverb]")
{
    constexpr double sampleRate = 48000.0;
    const auto input = test::noise (2, 24000, 12);
    // A tank at the check's defaults: Decay 3 s, prepared at 48 kHz, the setting under test applied and snapped, run
    // on a copy of the noise. The stage only when the check passes one; otherwise process() gets no stage at all.
    const auto runTank = [&] (const auto& configure,
        const std::function<void (float&, float&)>& stage = std::function<void (float&, float&)> {})
    {
        ReverbTank tank;
        tank.setDecay (3.0);
        tank.prepare (sampleRate, 2);
        configure (tank);
        tank.snap();
        auto data = input;
        float* channels[] = { data[0].data(), data[1].data() };
        if (stage)
            tank.process ({ channels, 2, 24000 }, { channels, 2, 24000 },
                [&stage] (float& left, float& right) { stage (left, right); });
        else
            tank.process ({ channels, 2, 24000 }, { channels, 2, 24000 });
        return data;
    };
    const auto stage = [] (float& left, float& right) { std::swap (left, right); };

    // The share, clamped to 0: the stage never reaches the line, so this is bit for bit the tank with no stage.
    CHECK (runTank ([] (ReverbTank& tank) { tank.setFeedbackShare (-0.5); }, stage)
        == runTank ([] (ReverbTank&) {}));
    // The share, clamped to 1: the tank with a share of 1.5 is bit for bit the tank with a share of 1.
    CHECK (runTank ([] (ReverbTank& tank) { tank.setFeedbackShare (1.5); }, stage)
        == runTank ([] (ReverbTank& tank) { tank.setFeedbackShare (1.0); }, stage));

    // The depth, clamped to 4 ms.
    CHECK (runTank ([] (ReverbTank& tank) { tank.setModulation (10.0); })
        == runTank ([] (ReverbTank& tank) { tank.setModulation (4.0); }));
    CHECK (runTank ([] (ReverbTank& tank) { tank.setModulation (-1.0); })
        == runTank ([] (ReverbTank& tank) { tank.setModulation (0.0); }));

    // The rate, floored at 0; the depth is above 0, so a negative rate could turn the reads backwards.
    CHECK (runTank ([] (ReverbTank& tank) { tank.setModulation (1.0, -0.6); })
        == runTank ([] (ReverbTank& tank) { tank.setModulation (1.0, 0.0); }));

    // The shortest line, floored at 1 ms; nothing runs, only the lengths are read.
    const auto lengths = [&] (double shortestSeconds)
    {
        ReverbTank tank;
        tank.setDecay (3.0);
        tank.prepare (sampleRate, 2);
        tank.setLengths (shortestSeconds, 0.04);
        tank.snap();
        std::vector<double> out;
        for (int i = 0; i < reverbTankLines; ++i)
            out.push_back (tank.lineSamples (i));
        return out;
    };
    const auto floored = lengths (0.001), below = lengths (0.0005);
    CHECK (floored == below);
    CHECK (below.front() == 53.0);
}

TEST_CASE ("Reverb tank: settled feedback gains follow a change in decay or size")
{
    constexpr double rate = 48000.0;
    for (const bool resize : { false, true })
    {
        CAPTURE (resize);
        ReverbTank warmed, fresh;
        warmed.prepare (rate, 2);
        fresh.prepare (rate, 2);
        test::Channels warmup (2, std::vector<float> (512));
        run (warmed, warmup);
        for (auto* tank : { &warmed, &fresh })
        {
            if (resize)
                tank->setSize (0.72);
            else
                tank->setDecay (0.65);
        }
        // Allow even the slow Size glide to settle before comparing to snap.
        test::Channels silence (2, std::vector<float> (4 * 48000));
        run (warmed, silence);
        warmed.reset();
        fresh.snap();
        const auto response = impulseResponse (warmed, rate, 0.25);
        const auto expected = impulseResponse (fresh, rate, 0.25);
        CHECK (std::equal (response.begin(), response.end(), expected.begin()));
    }
}

TEST_CASE ("Shortening Decay during a tone keeps the tank feedback smooth between runs", "[reverb]")
{
    constexpr double frequency = 440.0;
    for (const double rate : sampleRates)
    {
        ReverbTank tank;
        tank.setDecay (2.5);
        tank.setModulation (0.0);
        tank.prepare (rate, 2);
        auto tone = test::sine (frequency, -18.0, rate, static_cast<int> (rate));
        // An abrupt tone onset can still return through the tank during the measurement at high rates.
        const auto fade = static_cast<std::size_t> (0.05 * rate);
        for (std::size_t i = 0; i < fade; ++i)
            tone[i] *= static_cast<float> (0.5 - 0.5 * std::cos (std::numbers::pi * static_cast<double> (i) / static_cast<double> (fade)));
        const auto change = static_cast<std::ptrdiff_t> (0.75 * rate);
        test::Channels before (2, std::vector<float> (tone.begin(), tone.begin() + change));
        test::Channels after (2, std::vector<float> (tone.begin() + change, tone.end()));
        run (tank, before);
        tank.setDecay (0.2);
        run (tank, after);
        CAPTURE (rate);
        CHECK (test::discontinuity (after, frequency, rate, 0) < test::clickLimit);
    }
}
