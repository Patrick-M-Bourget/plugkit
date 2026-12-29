// Auto Gain by measurement (MeasuredAutoGain), new in plugkit: a stand-in plugin whose processing is a gain (or
// silence, or a tail) between measureInput and measureOutput, as a reverb or a compressor sits there.

#include "plugkit/MeasuredAutoGain.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace plugkit;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double sampleRate = 48000.0;

// A stand-in plugin around a MeasuredAutoGain: its input is pink noise at -20 dB RMS on each input channel (or silence
// while quiet() says so), and its processing gainDb (seconds) on every channel, the first input channel copied to any
// output channel past the inputs. Each block is measured in, processed and measured out; correctionDb() is read after
// each block.
struct Plugin
{
    int inputChannels = 2, outputChannels = 2, blockSize = 512;
    std::function<double (double seconds)> gainDb = [] (double) { return 0.0; };
    std::function<bool (double seconds)> quiet = [] (double) { return false; };
    // What the output is while the input is quiet: silence, or a tail of noise at -41 dB, 12 dB under what the input
    // made of it at -9 dB.
    bool tail = false;
    static constexpr float tailLevel = 0.0891f; // -21 dB under the -20 dB noise

    MeasuredAutoGain autoGain;
    std::vector<double> corrections; // after each block
    double seconds = 0.0;

    Plugin() { autoGain.prepare (sampleRate, 2, 2); }

    void prepare() { autoGain.prepare (sampleRate, inputChannels, outputChannels); }

    // Plays for duration seconds.
    void play (double duration)
    {
        const int total = static_cast<int> (duration * sampleRate);
        const auto noise = test::pinkNoise (std::max (inputChannels, outputChannels), total, -20.0, static_cast<std::uint32_t> (seconds * 10.0 + 3.0));
        std::vector<std::vector<float>> in (static_cast<std::size_t> (inputChannels), std::vector<float> (static_cast<std::size_t> (blockSize)));
        std::vector<std::vector<float>> out (static_cast<std::size_t> (outputChannels), std::vector<float> (static_cast<std::size_t> (blockSize)));
        std::vector<const float*> inPointers, outPointers;
        for (auto& channel : in)
            inPointers.push_back (channel.data());
        for (auto& channel : out)
            outPointers.push_back (channel.data());
        for (int start = 0; start + blockSize <= total; start += blockSize)
        {
            const bool silent = quiet (seconds);
            const double gain = std::pow (10.0, gainDb (seconds) / 20.0);
            for (std::size_t ch = 0; ch < in.size(); ++ch)
                for (int i = 0; i < blockSize; ++i)
                    in[ch][static_cast<std::size_t> (i)] = silent ? 0.0f : noise[ch][static_cast<std::size_t> (start + i)];
            autoGain.measureInput ({ inPointers.data(), inputChannels, blockSize });
            for (std::size_t ch = 0; ch < out.size(); ++ch)
                for (int i = 0; i < blockSize; ++i)
                {
                    const auto source = static_cast<std::size_t> (i);
                    const float dry = in[std::min (ch, in.size() - 1)][source];
                    out[ch][source] = silent ? (tail ? tailLevel * noise[ch][static_cast<std::size_t> (start + i)] : 0.0f) : static_cast<float> (gain * dry);
                }
            autoGain.measureOutput ({ outPointers.data(), outputChannels, blockSize });
            corrections.push_back (autoGain.correctionDb());
            seconds += blockSize / sampleRate;
        }
    }

    double correction() const { return autoGain.correctionDb(); }
};
} // namespace

TEST_CASE ("Measured Auto Gain starts at 0 dB and converges on the correction that undoes the processing's level change")
{
    const double changeDb = GENERATE (-12.0, -3.0, 6.0, 12.0);
    const int blockSize = GENERATE (37, 512, 4096);
    CAPTURE (changeDb, blockSize);
    Plugin plugin;
    plugin.blockSize = blockSize;
    plugin.gainDb = [=] (double) { return changeDb; };
    CHECK (plugin.correction() == 0.0);
    plugin.play (12.0);
    CHECK_THAT (plugin.correction(), WithinAbs (-changeDb, 0.2));
}

TEST_CASE ("Measured Auto Gain follows a change in the processing's level, the same way up or down, within 1 dB of 12 dB 5 s later")
{
    const double fromDb = GENERATE (0.0, 12.0);
    const double toDb = 12.0 - fromDb;
    CAPTURE (fromDb, toDb);
    Plugin plugin;
    plugin.gainDb = [=] (double seconds) { return seconds < 12.0 ? fromDb : toDb; };
    plugin.play (12.0);
    REQUIRE_THAT (plugin.correction(), WithinAbs (-fromDb, 0.2));
    const auto before = plugin.corrections.size();
    plugin.play (5.0);
    CHECK_THAT (plugin.correction(), WithinAbs (-toDb, 1.0));
    plugin.play (7.0);
    CHECK_THAT (plugin.correction(), WithinAbs (-toDb, 0.2));

    // Smoothly: it moves towards the new correction every block, never past it, by less than 1 dB a block.
    double worstStep = 0.0;
    for (auto i = before; i < plugin.corrections.size(); ++i)
    {
        const double step = plugin.corrections[i] - plugin.corrections[i - 1];
        worstStep = std::max (worstStep, std::abs (step));
        REQUIRE (step * (toDb - fromDb) <= 1.0e-6); // the correction falls as the level rises, and rises as it falls
        REQUIRE (std::abs (plugin.corrections[i] + toDb) <= std::abs (plugin.corrections[before - 1] + toDb) + 1.0e-6);
    }
    CHECK (worstStep < 1.0);
    CHECK (worstStep > 0.0);
}

TEST_CASE ("Measured Auto Gain holds its correction while the input is silent, whatever the output does")
{
    const bool tail = GENERATE (false, true);
    CAPTURE (tail);
    Plugin plugin;
    // Blocks of 480 samples: ten to a 100 ms step, so the silence starts and ends with a step.
    plugin.blockSize = 480;
    plugin.tail = tail;
    plugin.gainDb = [] (double) { return -9.0; };
    plugin.quiet = [] (double seconds) { return seconds >= 10.0 && seconds < 20.0; };
    plugin.play (10.0);
    REQUIRE_THAT (plugin.correction(), WithinAbs (9.0, 0.3));
    // Ten seconds of silence in, and silence or a tail out: from the first silent step on, nothing moves.
    const auto silenceStarts = plugin.corrections.size();
    plugin.play (10.0);
    const double held = plugin.corrections[silenceStarts + 10];
    for (auto i = silenceStarts + 10; i < plugin.corrections.size(); ++i)
        REQUIRE (plugin.corrections[i] == held);
    CHECK_THAT (held, WithinAbs (9.0, 0.3));
    // And it carries on from there once the input plays again.
    plugin.play (5.0);
    CHECK_THAT (plugin.correction(), WithinAbs (9.0, 0.3));
}

TEST_CASE ("A step more than 20 LU under the input's recent loudness isn't counted, until a lasting drop is followed")
{
    // Pink noise in at -20 dB for 10 s, then 25 dB lower; out, the input at -9 dB, then, for the first 0.5 s of the
    // drop, a tail at -35 dB that outlasts its source, then the input at -9 dB again. Blocks of 480 samples: ten to a
    // step.
    MeasuredAutoGain autoGain;
    autoGain.prepare (sampleRate, 2, 2);
    const int total = static_cast<int> (20.0 * sampleRate), blockSize = 480;
    const auto noise = test::pinkNoise (2, total, -20.0, 5);
    const auto tail = test::pinkNoise (2, total, -35.0, 6);
    std::vector<std::vector<float>> in (2, std::vector<float> (blockSize)), out = in;
    const float* inPointers[] = { in[0].data(), in[1].data() };
    const float* outPointers[] = { out[0].data(), out[1].data() };
    std::vector<double> corrections;
    for (int start = 0; start < total; start += blockSize)
    {
        const double seconds = start / sampleRate;
        const bool dropped = seconds >= 10.0, tailing = dropped && seconds < 10.5;
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < blockSize; ++i)
            {
                const auto n = static_cast<std::size_t> (start + i);
                in[ch][static_cast<std::size_t> (i)] = noise[ch][n] * (dropped ? 0.0562f : 1.0f); // -25 dB
                out[ch][static_cast<std::size_t> (i)] = tailing ? tail[ch][n] : 0.3548f * in[ch][static_cast<std::size_t> (i)]; // -9 dB
            }
        autoGain.measureInput ({ inPointers, 2, blockSize });
        autoGain.measureOutput ({ outPointers, 2, blockSize });
        corrections.push_back (autoGain.correctionDb());
    }
    const auto at = [&] (double seconds) { return corrections[static_cast<std::size_t> (seconds * sampleRate / blockSize) - 1]; };
    REQUIRE_THAT (at (10.0), WithinAbs (9.0, 0.3));
    // The tail, 26 dB over what the input makes, isn't counted: the correction holds through it.
    CHECK (at (10.5) == at (10.0));
    // The drop lasts, so it is counted again, and as the processing hasn't changed, the correction stays.
    CHECK (at (12.0) != at (10.5));
    CHECK_THAT (at (20.0), WithinAbs (9.0, 0.3));
}

TEST_CASE ("Measured Auto Gain stays within +/-24 dB, even when the processing leaves silence or adds 40 dB")
{
    const bool silence = GENERATE (false, true);
    CAPTURE (silence);
    Plugin plugin;
    plugin.gainDb = [=] (double) { return silence ? -400.0 : 40.0; };
    plugin.play (15.0);
    for (double correction : plugin.corrections)
        REQUIRE (std::abs (correction) <= MeasuredAutoGain::limitDb);
    CHECK_THAT (plugin.correction(), WithinAbs (silence ? MeasuredAutoGain::limitDb : -MeasuredAutoGain::limitDb, 0.05));
}

TEST_CASE ("A mono input and the same audio on both channels of a stereo output measure the same: no correction")
{
    Plugin plugin;
    plugin.inputChannels = 1;
    plugin.outputChannels = 2;
    plugin.prepare();
    plugin.play (8.0);
    CHECK_THAT (plugin.correction(), WithinAbs (0.0, 0.05));
}

TEST_CASE ("reset holds the correction it is given, within the limit, and the measurement glides away from it")
{
    Plugin plugin;
    plugin.autoGain.reset (-6.0);
    CHECK (plugin.correction() == -6.0);
    plugin.autoGain.reset (40.0);
    CHECK (plugin.correction() == MeasuredAutoGain::limitDb);
    plugin.autoGain.reset (-6.0);
    plugin.play (0.5);
    // A few steps in, nowhere near 0 dB yet.
    CHECK (plugin.correction() < -3.0);
    CHECK (plugin.correction() > -6.0);
}

TEST_CASE ("Measured Auto Gain allocates nothing as it measures")
{
    MeasuredAutoGain autoGain;
    autoGain.prepare (sampleRate, 2, 2);
    const auto noise = test::pinkNoise (2, 48000, -20.0);
    const float* channels[] = { noise[0].data(), noise[1].data() };
    test::AllocationGuard guard;
    for (int start = 0; start + 480 <= 48000; start += 480)
    {
        const float* piece[] = { channels[0] + start, channels[1] + start };
        autoGain.measureInput ({ piece, 2, 480 });
        autoGain.measureOutput ({ piece, 2, 480 });
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Measured Auto Gain glide: a tenth of the way to its aim each step, 24 dB when the output is silent")
{
    const bool silent = GENERATE (false, true);
    CAPTURE (silent);
    MeasuredAutoGain autoGain;
    autoGain.prepare (sampleRate, 2, 2);
    // Blocks of 4800 samples, one step each: the output is half of the input sample for sample, a K-weighted step's
    // input mean square is exactly 4x its output's, so the aim is 10 log10 (4) from the first step. A silent output
    // makes the aim the limit, 24 dB.
    const int blocks = 30;
    const auto noise = test::pinkNoise (2, blocks * 4800, -20.0, 11);
    const double aim = silent ? MeasuredAutoGain::limitDb : 10.0 * std::log10 (4.0);
    std::vector<std::vector<float>> out (2, std::vector<float> (4800));
    const float* outPointers[] = { out[0].data(), out[1].data() };
    CHECK (autoGain.correctionDb() == 0.0);
    for (int k = 1; k <= blocks; ++k)
    {
        const auto start = static_cast<std::size_t> ((k - 1) * 4800);
        const float* piece[] = { noise[0].data() + start, noise[1].data() + start };
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 4800; ++i)
                out[ch][static_cast<std::size_t> (i)] = silent ? 0.0f : 0.5f * noise[ch][start + static_cast<std::size_t> (i)];
        autoGain.measureInput ({ piece, 2, 4800 });
        autoGain.measureOutput ({ outPointers, 2, 4800 });
        REQUIRE_THAT (autoGain.correctionDb(), WithinAbs (aim * (1.0 - std::exp (-0.1 * k)), 1.0e-9));
    }
}

TEST_CASE ("Measured Auto Gain glide after one block of 40 steps: only its last 32 count")
{
    MeasuredAutoGain autoGain;
    autoGain.prepare (sampleRate, 2, 2);
    // One block of 192000 samples: 40 steps, but the pending queue holds 32, so the first 8 steps are dropped and
    // the last 32 are counted; the aim is 10 log10 (4), and a step moves the correction a tenth of the way to it.
    const int total = 192000;
    const auto noise = test::pinkNoise (2, total + 4800, -20.0, 13);
    const double aim = 10.0 * std::log10 (4.0);
    std::vector<std::vector<float>> out (2, std::vector<float> (total));
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (int i = 0; i < total; ++i)
            out[ch][static_cast<std::size_t> (i)] = 0.5f * noise[ch][static_cast<std::size_t> (i)];
    const float* inPointers[] = { noise[0].data(), noise[1].data() };
    const float* outPointers[] = { out[0].data(), out[1].data() };
    autoGain.measureInput ({ inPointers, 2, total });
    autoGain.measureOutput ({ outPointers, 2, total });
    CHECK_THAT (autoGain.correctionDb(), WithinAbs (aim * (1.0 - std::exp (-3.2)), 1.0e-9));
    // One more block, the queue back in step: this step counts too.
    const auto start = static_cast<std::size_t> (total);
    std::vector<float> out0(4800), out1(4800);
    const float* piece[] = { noise[0].data() + start, noise[1].data() + start };
    const float* lastPointers[] = { out0.data(), out1.data() };
    for (int i = 0; i < 4800; ++i)
    {
        out0[static_cast<std::size_t> (i)] = 0.5f * noise[0][start + static_cast<std::size_t> (i)];
        out1[static_cast<std::size_t> (i)] = 0.5f * noise[1][start + static_cast<std::size_t> (i)];
    }
    autoGain.measureInput ({ piece, 2, 4800 });
    autoGain.measureOutput ({ lastPointers, 2, 4800 });
    CHECK_THAT (autoGain.correctionDb(), WithinAbs (aim * (1.0 - std::exp (-3.3)), 1.0e-9));
}

TEST_CASE ("Measured Auto Gain preserves independent stereo histories across steps and partial blocks")
{
    // Duplicate the stereo pair so the general path sees the same mean square.
    // Drive each channel with different input and output to expose state swaps.
    MeasuredAutoGain stereo, reference;
    stereo.prepare (sampleRate, 2, 2);
    reference.prepare (sampleRate, 4, 4);
    const auto noise = test::pinkNoise (4, 10000, -20.0, 23);
    for (int n : { 4799, 2, 16, 10000, 1, 511, 4800 })
    {
        const float* in[] { noise[0].data(), noise[1].data(), noise[0].data(), noise[1].data() };
        const float* out[] { noise[2].data(), noise[3].data(), noise[2].data(), noise[3].data() };
        stereo.measureInput ({ in, 2, n });
        stereo.measureOutput ({ out, 2, n });
        reference.measureInput ({ in, 4, n });
        reference.measureOutput ({ out, 4, n });
        CHECK_THAT (stereo.correctionDb(), WithinAbs (reference.correctionDb(), 1.0e-10));
    }
}
