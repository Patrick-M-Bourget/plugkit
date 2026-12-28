// The delay line, ported from comp1's tests/engine/DelayLineTest.cpp (comp1 at 754016a), with the reads between
// samples added: a whole number of samples is the whole-sample read bit for bit, a read between samples is within its
// interpolation's error bound of a band-limited reference (a sine delayed exactly), for a fixed delay and a moving one,
// the same however the audio is cut, and nothing allocates once prepared. Then the reads for feedback and stereo:
// Hermite and allpass reads within their own error bounds, a delay of its own on each channel, reads before writing
// (several a sample) matching separate lines, a loop of N samples echoing exactly N samples apart, and a length in
// seconds. Then the clear: the line and its allpass reads go silent again, the length is kept, and nothing
// allocates.

#include "plugkit/AudioBlock.h"
#include "plugkit/DelayLine.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>
#include <vector>

using namespace plugkit;

// The tests feed a ramp (sample n = n + 1, so silence (0) is distinct from every input) and check exact float
// equality, with absolute stream positions tracked across blocks.

static std::vector<float> rampBlock (int firstAbsoluteIndex, int size)
{
    std::vector<float> block (static_cast<std::size_t> (size));
    for (int i = 0; i < size; ++i)
        block[static_cast<std::size_t> (i)] = static_cast<float> (firstAbsoluteIndex + i + 1);
    return block;
}

TEST_CASE ("Delay Line delays by the full length in place")
{
    const int length = GENERATE (1, 5, 64);
    CAPTURE (length);
    const std::vector<int> blocks { 3, 7, 1, 20, 2, 30, 21, 7, 10 };

    DelayLine line;
    line.prepare (1, length);
    REQUIRE (line.getLength() == length);

    int absoluteIndex = 0;
    for (const int size : blocks)
    {
        auto samples = rampBlock (absoluteIndex, size);
        std::vector<float*> channels { samples.data() };
        AudioBlock block { channels.data(), 1, size };
        line.process (block);
        for (int i = 0; i < size; ++i)
        {
            const int n = absoluteIndex + i;
            const float expected = n < length ? 0.0f : static_cast<float> (n - length + 1);
            CAPTURE (n);
            CHECK (samples[static_cast<std::size_t> (i)] == expected);
        }
        absoluteIndex += size;
    }
}

TEST_CASE ("Delay Line passes delays from 0 to the length, and 0 passes the input through")
{
    const int delay = GENERATE (0, 1, 7, 8);
    CAPTURE (delay);
    constexpr int length = 8;
    const std::vector<int> blocks { 3, 7, 1, 20, 2 };

    DelayLine line;
    line.prepare (1, length);

    int absoluteIndex = 0;
    for (const int size : blocks)
    {
        auto in = rampBlock (absoluteIndex, size);
        std::vector<float> out (static_cast<std::size_t> (size), -1.0f);
        std::vector<const float*> inChannels { in.data() };
        std::vector<float*> outChannels { out.data() };
        ConstAudioBlock inBlock { inChannels.data(), 1, size };
        AudioBlock outBlock { outChannels.data(), 1, size };
        line.process (inBlock, outBlock, delay);
        for (int i = 0; i < size; ++i)
        {
            const int n = absoluteIndex + i;
            const float expected = n < delay ? 0.0f : static_cast<float> (n - delay + 1);
            CAPTURE (n);
            CHECK (out[static_cast<std::size_t> (i)] == expected);
        }
        absoluteIndex += size;
    }
}

TEST_CASE ("Delay Line leaves the input block untouched")
{
    DelayLine line;
    line.prepare (1, 8);

    auto in = rampBlock (0, 33);
    auto original = in;
    std::vector<float> out (static_cast<std::size_t> (in.size()), 0.0f);
    std::vector<const float*> inChannels { in.data() };
    std::vector<float*> outChannels { out.data() };
    const ConstAudioBlock inBlock { inChannels.data(), 1, 33 };
    AudioBlock outBlock { outChannels.data(), 1, 33 };
    line.process (inBlock, outBlock, 8);

    CHECK (in == original);
    for (int n = 0; n < 33; ++n)
    {
        const float expected = n < 8 ? 0.0f : static_cast<float> (n - 8 + 1);
        CAPTURE (n);
        CHECK (out[static_cast<std::size_t> (n)] == expected);
    }
}

TEST_CASE ("Delay Line delays channels independently, and works from one of its channels")
{
    DelayLine line;
    line.prepare (2, 8);

    std::vector<float> channelA = rampBlock (0, 33);
    std::vector<float> channelB (static_cast<std::size_t> (channelA.size()));
    for (int n = 0; n < 33; ++n)
        channelB[static_cast<std::size_t> (n)] = 1000.0f + static_cast<float> (n + 1);

    std::vector<float*> channels { channelA.data(), channelB.data() };
    AudioBlock block { channels.data(), 2, 33 };
    line.process (block);

    for (int n = 0; n < 33; ++n)
    {
        float expectedA;
        float expectedB;
        if (n < 8)
        {
            expectedA = 0.0f;
            expectedB = 0.0f;
        }
        else
        {
            expectedA = static_cast<float> (n - 8 + 1);
            expectedB = 1000.0f + static_cast<float> (n - 8 + 1);
        }
        CAPTURE (n);
        CHECK (channelA[static_cast<std::size_t> (n)] == expectedA);
        CHECK (channelB[static_cast<std::size_t> (n)] == expectedB);
    }

    // One of the two channels, processed from the same line, still works on its own.
    DelayLine line2;
    line2.prepare (2, 8);
    std::vector<float> channelC = rampBlock (0, 12);
    std::vector<float*> oneChannel { channelC.data() };
    AudioBlock oneBlock { oneChannel.data(), 1, 12 };
    line2.process (oneBlock);
    for (int n = 0; n < 12; ++n)
    {
        const float expected = n < 8 ? 0.0f : static_cast<float> (n - 8 + 1);
        CAPTURE (n);
        CHECK (channelC[static_cast<std::size_t> (n)] == expected);
    }
}

TEST_CASE ("Delay Line reads back written samples as history")
{
    DelayLine line;
    line.prepare (1, 5);

    auto written = rampBlock (0, 10);
    std::vector<const float*> writtenChannels { written.data() };
    const ConstAudioBlock writtenBlock { writtenChannels.data(), 1, 10 };
    line.write (writtenBlock);

    auto fed = rampBlock (10, 7);
    std::vector<float> out (static_cast<std::size_t> (fed.size()), -1.0f);
    std::vector<const float*> fedChannels { fed.data() };
    std::vector<float*> outChannels { out.data() };
    const ConstAudioBlock fedBlock { fedChannels.data(), 1, 7 };
    AudioBlock outBlock { outChannels.data(), 1, 7 };
    line.process (fedBlock, outBlock, 5);

    // The first outputs are the written samples' tail (stream positions 5..9), not silence.
    for (int n = 0; n < 7; ++n)
    {
        const int absoluteIndex = 10 + n;
        const float expected = static_cast<float> (absoluteIndex - 5 + 1);
        CAPTURE (absoluteIndex);
        CHECK (out[static_cast<std::size_t> (n)] == expected);
    }
}

TEST_CASE ("Delay Line starts silent again after re-prepare")
{
    DelayLine line;
    line.prepare (1, 8);

    std::vector<float> first = rampBlock (0, 12);
    std::vector<float*> firstChannels { first.data() };
    AudioBlock firstBlock { firstChannels.data(), 1, 12 };
    line.process (firstBlock);

    line.prepare (1, 8);
    REQUIRE (line.getLength() == 8);

    std::vector<float> second = rampBlock (0, 23);
    std::vector<float*> secondChannels { second.data() };
    AudioBlock secondBlock { secondChannels.data(), 1, 23 };
    line.process (secondBlock);
    for (int n = 0; n < 23; ++n)
    {
        const float expected = n < 8 ? 0.0f : static_cast<float> (n - 8 + 1);
        CAPTURE (n);
        CHECK (second[static_cast<std::size_t> (n)] == expected);
    }

    // Much smaller than the first phase: the position from the audio above must not outlive the new ring.
    line.prepare (1, 1);
    REQUIRE (line.getLength() == 1);

    std::vector<float> third = rampBlock (0, 10);
    std::vector<float*> thirdChannels { third.data() };
    AudioBlock thirdBlock { thirdChannels.data(), 1, 10 };
    line.process (thirdBlock);
    for (int n = 0; n < 10; ++n)
    {
        const float expected = n < 1 ? 0.0f : static_cast<float> (n - 1 + 1);
        CAPTURE (n);
        CHECK (third[static_cast<std::size_t> (n)] == expected);
    }
}

// clear() empties the line and every allpass state, keeps the length, and allocates nothing. The allpass check
// pins the state reset; the ramp after a second clear pins the whole-sample silence and that the line still holds 400.
TEST_CASE ("Delay Line: clear() silences the line and its allpass reads, keeps its length and allocates nothing")
{
    DelayLine line;
    line.prepare (2, 400);

    auto audio = test::noise (2, 1000);
    float* audioPointers[] { audio[0].data(), audio[1].data() };
    const AudioBlock audioBlock { audioPointers, 2, 1000 };
    const ConstAudioBlock audioIn { audioBlock.channels, 2, 1000 };
    line.process (audioIn, audioBlock, 99.3, Interpolation::allpass);
    REQUIRE (audio[0][999] != 0.0f);
    REQUIRE (audio[1][999] != 0.0f);

    {
        test::AllocationGuard guard;
        line.clear();
        CHECK (guard.allocations() == 0);
    }
    CHECK (line.getLength() == 400);

    std::vector<std::vector<float>> silent (2, std::vector<float> (600, 0.0f));
    float* silentPointers[] { silent[0].data(), silent[1].data() };
    const AudioBlock silenced { silentPointers, 2, 600 };
    const ConstAudioBlock silencedIn { silenced.channels, 2, 600 };

    line.process (silencedIn, silenced, 99.3, Interpolation::allpass);
    for (int ch = 0; ch < 2; ++ch)
        for (int n = 0; n < 600; ++n)
        {
            CAPTURE (ch, n);
            CHECK (silent[static_cast<std::size_t> (ch)][static_cast<std::size_t> (n)] == 0.0f);
        }

    // Fill the line again with whole-sample audio, then clear it once more: the ramp after that clear reads silence
    // for n < 400 and the ramp from 400 on, pinning the whole-sample silence and that the line still holds 400.
    auto filled = test::noise (2, 1000);
    float* filledPointers[] { filled[0].data(), filled[1].data() };
    const AudioBlock filledBlock { filledPointers, 2, 1000 };
    const ConstAudioBlock filledIn { filledBlock.channels, 2, 1000 };
    line.process (filledIn, filledBlock, 400);
    REQUIRE (filled[0][999] != 0.0f);
    REQUIRE (filled[1][999] != 0.0f);

    line.clear();

    std::vector<std::vector<float>> ramp (2, rampBlock (0, 500));
    float* rampPointers[] { ramp[0].data(), ramp[1].data() };
    const AudioBlock rampAudio { rampPointers, 2, 500 };
    const ConstAudioBlock rampIn { rampAudio.channels, 2, 500 };
    line.process (rampIn, rampAudio, 400);
    for (int ch = 0; ch < 2; ++ch)
        for (int n = 0; n < 500; ++n)
        {
            const float expected = n < 400 ? 0.0f : static_cast<float> (n - 400 + 1);
            CAPTURE (ch, n);
            CHECK (ramp[static_cast<std::size_t> (ch)][static_cast<std::size_t> (n)] == expected);
        }
}

TEST_CASE ("Delay Line passes through with a negative length")
{
    DelayLine line;
    line.prepare (1, -5);
    REQUIRE (line.getLength() == 0);

    std::vector<float> samples = rampBlock (0, 12);
    const auto original = samples;
    std::vector<float*> channels { samples.data() };
    AudioBlock block { channels.data(), 1, 12 };
    line.process (block);

    CHECK (samples == original);
}

namespace
{

// Raw bits, so NaN and inf survive the comparison.
std::vector<std::uint32_t> bitsOf (const std::vector<float>& samples)
{
    std::vector<std::uint32_t> bits (samples.size());
    std::memcpy (bits.data(), samples.data(), samples.size() * sizeof (float));
    return bits;
}

// One channel through a fresh line of length, in pieces cut at sizes (repeated), each piece's delay from delayAt
// (n), n the stream's sample, through read.
template <typename Read>
std::vector<float> throughLine (const std::vector<float>& input, int length, const std::vector<int>& sizes, Read&& read)
{
    DelayLine line;
    line.prepare (1, length);
    std::vector<float> output (input.size());
    std::size_t start = 0;
    for (std::size_t piece = 0; start < input.size(); ++piece)
    {
        const auto size = std::min (static_cast<std::size_t> (sizes[piece % sizes.size()]), input.size() - start);
        const float* in = input.data() + start;
        float* out = output.data() + start;
        read (line, ConstAudioBlock { &in, 1, static_cast<int> (size) }, AudioBlock { &out, 1, static_cast<int> (size) }, static_cast<int> (start));
        start += size;
    }
    return output;
}

std::vector<float> sine (double cyclesPerSample, int numSamples)
{
    std::vector<float> samples (static_cast<std::size_t> (numSamples));
    for (int n = 0; n < numSamples; ++n)
        samples[static_cast<std::size_t> (n)] = static_cast<float> (std::sin (2.0 * std::numbers::pi * cyclesPerSample * n));
    return samples;
}

// The interpolation's error bound on a unit sine at w radians a sample, from the remainder of the polynomial
// through its points: linear, w^2 / 2 times the largest |f (1 - f)|, 1/4; Lagrange through 4 points, w^4 / 24
// times the largest |(f + 1) f (f - 1) (f - 2)| on [0, 1], 9/16. Plus float rounding.
double errorBound (Interpolation interpolation, double w)
{
    const double rounding = 1.0e-6;
    return interpolation == Interpolation::linear ? w * w / 8.0 + rounding : 3.0 * std::pow (w, 4.0) / 128.0 + rounding;
}

} // namespace

TEST_CASE ("Delay Line: a read between samples at a whole number of samples is the whole-sample read, bit for bit")
{
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::lagrange);
    const int delay = GENERATE (0, 1, 7, 8);
    if (interpolation == Interpolation::lagrange && delay == 0)
        return;
    CAPTURE (interpolation == Interpolation::linear, delay);
    constexpr int length = 8;
    const std::vector<int> sizes { 3, 7, 1, 20, 2 };

    auto input = test::noise (1, 200)[0];
    input[17] = std::numeric_limits<float>::quiet_NaN();
    input[40] = std::numeric_limits<float>::infinity();

    const auto whole = throughLine (input, length, sizes, [delay] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, delay);
    });
    const auto between = throughLine (input, length, sizes, [delay, interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, static_cast<double> (delay), interpolation);
    });
    CHECK (bitsOf (between) == bitsOf (whole));
}

TEST_CASE ("Delay Line: a fixed delay between samples is a sine delayed exactly, within the interpolation's error")
{
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::lagrange);
    const double frequency = GENERATE (100.0, 1000.0, 5000.0);
    const double delay = GENERATE (1.25, 2.5, 10.75, 31.5, 32.0);
    CAPTURE (interpolation == Interpolation::linear, frequency, delay);
    constexpr double sampleRate = 48000.0;
    constexpr int length = 32;
    constexpr int total = 2000;

    const double cycles = frequency / sampleRate;
    const auto output = throughLine (sine (cycles, total), length, { 64, 5, 1 }, [delay, interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, delay, interpolation);
    });

    const double w = 2.0 * std::numbers::pi * cycles;
    double worst = 0.0;
    for (int n = length + 2; n < total; ++n)
        worst = std::max (worst, std::abs (output[static_cast<std::size_t> (n)] - std::sin (w * (n - delay))));
    CHECK (worst <= errorBound (interpolation, w));
}

TEST_CASE ("Delay Line: a moving delay is a sine delayed by each sample's delay, within the interpolation's error")
{
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::lagrange);
    CAPTURE (interpolation == Interpolation::linear);
    constexpr double sampleRate = 48000.0;
    constexpr int length = 480; // 10 ms
    constexpr int total = 9600;
    constexpr double cycles = 1000.0 / sampleRate;

    // A chorus's sweep: 5 ms either side of 5 ms, at 3 Hz.
    const auto delayOf = [] (int n) { return 240.0 + 236.0 * std::sin (2.0 * std::numbers::pi * 3.0 / sampleRate * n); };
    const auto output = throughLine (sine (cycles, total), length, { 64, 5, 1, 333 }, [&] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int start) {
        line.process (in, out, [&] (int i) { return delayOf (start + i); }, interpolation);
    });

    const double w = 2.0 * std::numbers::pi * cycles;
    double worst = 0.0;
    for (int n = length + 2; n < total; ++n)
        worst = std::max (worst, std::abs (output[static_cast<std::size_t> (n)] - std::sin (w * (n - delayOf (n)))));
    CHECK (worst <= errorBound (interpolation, w));
}

TEST_CASE ("Delay Line: a moving delay is the same however the audio is cut, and a still one is the fixed read")
{
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::lagrange);
    CAPTURE (interpolation == Interpolation::linear);
    constexpr int length = 64;
    const auto input = test::noise (1, 3000)[0];
    const auto delayOf = [] (int n) { return 32.0 + 30.0 * std::sin (0.01 * n); };
    const auto moving = [&] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int start) {
        line.process (in, out, [&] (int i) { return delayOf (start + i); }, interpolation);
    };

    const auto whole = throughLine (input, length, { 3000 }, moving);
    for (const auto& sizes : std::vector<std::vector<int>> { { 1 }, { 7 }, { 64, 5, 1, 333 } })
        CHECK (bitsOf (throughLine (input, length, sizes, moving)) == bitsOf (whole));

    const auto still = throughLine (input, length, { 64, 5, 1 }, [interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, [] (int) { return 20.375; }, interpolation);
    });
    const auto fixed = throughLine (input, length, { 3000 }, [interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, 20.375, interpolation);
    });
    CHECK (bitsOf (still) == bitsOf (fixed));
}

TEST_CASE ("Delay Line: a read between samples works in place and on two channels at once")
{
    constexpr int length = 16;
    auto channels = test::noise (2, 500);
    const auto original = channels;

    DelayLine line;
    line.prepare (2, length);
    float* pointers[] { channels[0].data(), channels[1].data() };
    const AudioBlock block { pointers, 2, 500 };
    line.process ({ block.channels, 2, 500 }, block, [] (int i) { return 4.0 + 0.01 * i; }, Interpolation::lagrange);

    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        const auto alone = throughLine (original[ch], length, { 500 }, [] (DelayLine& one, ConstAudioBlock in, AudioBlock out, int) {
            one.process (in, out, [] (int i) { return 4.0 + 0.01 * i; }, Interpolation::lagrange);
        });
        CHECK (bitsOf (channels[ch]) == bitsOf (alone));
    }
}

TEST_CASE ("Delay Line: nothing allocates once prepared, whatever the read")
{
    DelayLine line;
    line.prepare (2, 480);
    auto audio = test::noise (2, 4000);
    float* pointers[] { audio[0].data(), audio[1].data() };
    const AudioBlock block { pointers, 2, 4000 };
    const ConstAudioBlock input { block.channels, 2, 4000 };

    test::AllocationGuard guard;
    line.process (block);
    line.process (input, block, 100);
    line.write (input);
    line.process (input, block, 99.5, Interpolation::linear);
    line.process (input, block, [] (int i) { return 240.0 + 200.0 * std::sin (0.001 * i); }, Interpolation::lagrange);
    CHECK (guard.allocations() == 0);
}

namespace
{
// Hermite's and the allpass's error on a unit sine at w radians a sample, as measured over the delays and frequencies
// below with room to spare: Hermite's under w^3 / 40, the allpass's (all of it phase, since its level is flat) under
// w^3 / 15. Plus float rounding.
double feedbackReadErrorBound (Interpolation interpolation, double w)
{
    const double rounding = 1.0e-6;
    return std::pow (w, 3.0) / (interpolation == Interpolation::hermite ? 32.0 : 12.0) + rounding;
}

} // namespace

TEST_CASE ("Delay Line: Hermite and allpass reads at a whole number of samples are the whole-sample read, bit for bit")
{
    const auto interpolation = GENERATE (Interpolation::hermite, Interpolation::allpass);
    const int delay = GENERATE (1, 2, 7, 8);
    CAPTURE (interpolation == Interpolation::hermite, delay);
    constexpr int length = 8;
    const std::vector<int> sizes { 3, 7, 1, 20, 2 };

    auto input = test::noise (1, 200)[0];
    input[17] = std::numeric_limits<float>::quiet_NaN();
    input[40] = std::numeric_limits<float>::infinity();

    const auto whole = throughLine (input, length, sizes, [delay] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, delay);
    });
    const auto between = throughLine (input, length, sizes, [delay, interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, static_cast<double> (delay), interpolation);
    });
    CHECK (bitsOf (between) == bitsOf (whole));
}

TEST_CASE ("Delay Line: a fixed delay through a Hermite or allpass read is a sine delayed exactly, within its error")
{
    const auto interpolation = GENERATE (Interpolation::hermite, Interpolation::allpass);
    const double frequency = GENERATE (100.0, 1000.0, 5000.0, 10000.0);
    const double delay = GENERATE (1.25, 2.5, 3.9, 5.1, 10.75, 31.5, 32.0);
    CAPTURE (interpolation == Interpolation::hermite, frequency, delay);
    constexpr double sampleRate = 48000.0;
    constexpr int length = 32;
    constexpr int total = 2000;

    const double cycles = frequency / sampleRate;
    const auto output = throughLine (sine (cycles, total), length, { 64, 5, 1 }, [delay, interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
        line.process (in, out, delay, interpolation);
    });

    // Past the allpass's start, which dies away by a factor of at least 3 a sample.
    const double w = 2.0 * std::numbers::pi * cycles;
    double worst = 0.0;
    for (int n = length + 40; n < total; ++n)
        worst = std::max (worst, std::abs (output[static_cast<std::size_t> (n)] - std::sin (w * (n - delay))));
    CHECK (worst <= feedbackReadErrorBound (interpolation, w));
}

TEST_CASE ("Delay Line: Hermite dulls less than linear, and the allpass passes every frequency at full level")
{
    constexpr double sampleRate = 48000.0;
    constexpr double delay = 10.5; // the worst fraction for linear's dulling
    const auto responseOf = [] (Interpolation interpolation) {
        std::vector<float> impulse (512);
        impulse[0] = 1.0f;
        return throughLine (impulse, 32, { 512 }, [interpolation] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
            line.process (in, out, delay, interpolation);
        });
    };
    const auto linear = responseOf (Interpolation::linear);
    const auto hermite = responseOf (Interpolation::hermite);
    const auto allpass = responseOf (Interpolation::allpass);
    for (const double frequency : { 100.0, 1000.0, 5000.0, 10000.0, 18000.0, 23000.0 })
    {
        CAPTURE (frequency);
        // Linear's half-sample read is the average of two samples: cos (w / 2).
        const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
        const double linearLevel = std::abs (test::responseAt (linear, frequency, sampleRate));
        CHECK (std::abs (linearLevel - std::cos (w / 2.0)) <= 1.0e-6);
        CHECK (std::abs (test::responseAt (hermite, frequency, sampleRate)) >= linearLevel);
        CHECK (std::abs (std::abs (test::responseAt (allpass, frequency, sampleRate)) - 1.0) <= 1.0e-6);
    }
}

TEST_CASE ("Delay Line: each channel's own delay is the delay of a line of its own")
{
    const auto interpolation = GENERATE (Interpolation::linear, Interpolation::lagrange, Interpolation::hermite, Interpolation::allpass);
    CAPTURE (static_cast<int> (interpolation));
    constexpr int length = 64;
    constexpr int total = 1500;
    auto channels = test::noise (2, total);
    const auto original = channels;
    // Left and right at different times, the right one moving, as a stereo delay's.
    const auto delayOf = [] (int ch, int n) { return ch == 0 ? 12.25 : 30.0 + 20.0 * std::sin (0.003 * n); };

    DelayLine line;
    line.prepare (2, length);
    float* pointers[] { channels[0].data(), channels[1].data() };
    std::size_t start = 0;
    for (const int size : { 64, 5, 1, 333, 1097 })
    {
        float* piece[] { pointers[0] + start, pointers[1] + start };
        const AudioBlock block { piece, 2, size };
        line.process ({ block.channels, 2, size }, block, [&] (int ch, int i) { return delayOf (ch, static_cast<int> (start) + i); }, interpolation);
        start += static_cast<std::size_t> (size);
    }
    REQUIRE (start == total);

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto alone = throughLine (original[static_cast<std::size_t> (ch)], length, { total }, [&] (DelayLine& one, ConstAudioBlock in, AudioBlock out, int) {
            one.process (in, out, [&] (int i) { return delayOf (ch, i); }, interpolation);
        });
        CHECK (bitsOf (channels[static_cast<std::size_t> (ch)]) == bitsOf (alone));
    }
}

TEST_CASE ("Delay Line: reads before writing, several a sample, are the reads of separate lines")
{
    constexpr int length = 100;
    constexpr int total = 3000;
    const auto input = test::noise (1, total)[0];
    // Each tap read d samples before writing is a line written then read at d.
    const auto writeThenRead = [&] (auto delayAt, Interpolation interpolation) {
        return throughLine (input, length, { total }, [&] (DelayLine& line, ConstAudioBlock in, AudioBlock out, int) {
            line.process (in, out, [&] (int i) { return delayAt (i); }, interpolation);
        });
    };
    const auto fixedA = [] (int) { return 1.0; };
    const auto fixedB = [] (int) { return 37.0; };
    const auto movingC = [] (int n) { return 50.0 + 45.0 * std::sin (0.002 * n); };
    const auto fixedD = [] (int) { return 99.6; };
    const auto movingE = [] (int n) { return 20.0 + 10.0 * std::sin (0.0005 * n); };

    std::vector<float> a (total), b (total), c (total), d (total), e (total), f (total);
    DelayLine line;
    line.prepare (1, length);
    AllpassState allpass;
    for (int n = 0; n < total; ++n)
    {
        const auto i = static_cast<std::size_t> (n);
        a[i] = line.read (0, fixedA (n), Interpolation::linear);
        b[i] = line.read (0, fixedB (n), Interpolation::linear);
        c[i] = line.read (0, movingC (n), Interpolation::lagrange);
        d[i] = line.read (0, fixedD (n), Interpolation::hermite);
        e[i] = line.read (0, movingE (n), allpass);
        f[i] = line.read (0, static_cast<double> (length), Interpolation::linear);
        line.write (0, input[i]);
        line.advance();
    }
    CHECK (bitsOf (a) == bitsOf (writeThenRead (fixedA, Interpolation::linear)));
    CHECK (bitsOf (b) == bitsOf (writeThenRead (fixedB, Interpolation::linear)));
    CHECK (bitsOf (c) == bitsOf (writeThenRead (movingC, Interpolation::lagrange)));
    CHECK (bitsOf (d) == bitsOf (writeThenRead (fixedD, Interpolation::hermite)));
    CHECK (bitsOf (e) == bitsOf (writeThenRead (movingE, Interpolation::allpass)));
    CHECK (bitsOf (f) == bitsOf (writeThenRead ([] (int) { return static_cast<double> (length); }, Interpolation::linear)));
}

TEST_CASE ("Delay Line: a loop of N samples puts its echoes exactly N samples apart, decaying by its gain")
{
    const int loop = GENERATE (1, 2, 37, 480);
    const float gain = GENERATE (0.5f, 0.9f);
    CAPTURE (loop, gain);
    const int total = loop * 12 + 5;

    std::vector<float> impulse (static_cast<std::size_t> (total));
    impulse[0] = 1.0f;

    DelayLine line;
    line.prepare (1, loop);
    std::vector<float> echoes (static_cast<std::size_t> (total));
    for (int n = 0; n < total; ++n)
    {
        const float fedBack = line.read (0, static_cast<double> (loop), Interpolation::linear);
        echoes[static_cast<std::size_t> (n)] = fedBack;
        line.write (0, impulse[static_cast<std::size_t> (n)] + gain * fedBack);
        line.advance();
    }

    float expected = 1.0f;
    for (int n = 0; n < total; ++n)
    {
        CAPTURE (n);
        if (n > 0 && n % loop == 0)
        {
            CHECK (echoes[static_cast<std::size_t> (n)] == expected);
            expected *= gain;
        }
        else
            CHECK (echoes[static_cast<std::size_t> (n)] == 0.0f);
    }
}

TEST_CASE ("Delay Line: a loop between samples responds as a loop of that length, within its read's error")
{
    // A loop of 20.5 samples with gain 0.7, as y[n] = x[n] + 0.7 y[n - 20.5]: its response at w is
    // 1 / (1 - 0.7 e^(-jw 20.5)), up to the read's own error at w. The allpass's error is in phase alone, so its loop
    // keeps its peaks' level.
    constexpr double sampleRate = 48000.0;
    constexpr double loop = 20.5;
    constexpr double gain = 0.7;
    constexpr int total = 8192; // 0.7 to the power 400: the response has died away

    for (const auto interpolation : { Interpolation::linear, Interpolation::lagrange, Interpolation::hermite, Interpolation::allpass })
    {
        CAPTURE (static_cast<int> (interpolation));
        DelayLine line;
        line.prepare (1, 32);
        AllpassState state;
        std::vector<float> response (total);
        for (int n = 0; n < total; ++n)
        {
            const float fedBack = interpolation == Interpolation::allpass ? line.read (0, loop, state) : line.read (0, loop, interpolation);
            const float out = (n == 0 ? 1.0f : 0.0f) + static_cast<float> (gain) * fedBack;
            response[static_cast<std::size_t> (n)] = out;
            line.write (0, out);
            line.advance();
        }
        for (const double frequency : { 100.0, 1000.0, 3000.0 })
        {
            CAPTURE (frequency);
            const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
            const std::complex<double> ideal = 1.0 / (1.0 - gain * std::polar (1.0, -w * loop));
            const std::complex<double> measured = test::responseAt (response, frequency, sampleRate);
            // An error e in the read moves the loop's response by under g e / (1 - g)^2 of the ideal's level.
            const bool polynomial = interpolation == Interpolation::linear || interpolation == Interpolation::lagrange;
            const double readError = polynomial ? errorBound (interpolation, w) : feedbackReadErrorBound (interpolation, w);
            CHECK (std::abs (measured - ideal) <= gain / ((1.0 - gain) * (1.0 - gain)) * readError * std::abs (ideal) + 1.0e-5);
        }
    }
}

TEST_CASE ("Delay Line: a length in seconds holds that delay at the rate")
{
    CHECK (delaySamplesFor (0.1, 48000.0) == 4800);
    CHECK (delaySamplesFor (1.0, 44100.0) == 44100);
    CHECK (delaySamplesFor (0.0105, 44100.0) == 464); // 463.05, rounded up
    CHECK (delaySamplesFor (2.0, 192000.0) == 384000);
    CHECK (delaySamplesFor (0.0, 48000.0) == 0);
    CHECK (delaySamplesFor (-1.0, 48000.0) == 0);

    DelayLine line;
    line.prepare (2, 2.5, 96000.0);
    CHECK (line.getLength() == 240000);
    CHECK (line.getNumChannels() == 2);
}

TEST_CASE ("Delay Line: nothing allocates once prepared, reading before writing or per channel")
{
    DelayLine line;
    line.prepare (2, 0.01, 48000.0);
    auto audio = test::noise (2, 4000);
    float* pointers[] { audio[0].data(), audio[1].data() };
    const AudioBlock block { pointers, 2, 4000 };
    const ConstAudioBlock input { block.channels, 2, 4000 };
    AllpassState states[2];

    test::AllocationGuard guard;
    line.process (input, block, [] (int ch, int i) { return 100.0 + 50.0 * ch + 0.01 * i; }, Interpolation::hermite);
    line.process (input, block, 99.5, Interpolation::allpass);
    for (int n = 0; n < 4000; ++n)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            const float a = line.read (ch, 3.5, Interpolation::hermite);
            const float b = line.read (ch, 200.25, states[ch]);
            line.write (ch, 0.5f * (a + b) + audio[static_cast<std::size_t> (ch)][static_cast<std::size_t> (n)]);
        }
        line.advance();
    }
    CHECK (guard.allocations() == 0);
}

TEST_CASE ("Delay Line: whole and allpass reference taps match separate reads through wraparound")
{
    DelayLine line;
    line.prepare (2, 8);
    AllpassState state[2], reference[2];
    for (int n = 0; n < 40; ++n)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            const int delay = 1 + n % 8;
            CHECK (line.readWhole (ch, delay) == line.read (ch, delay, Interpolation::linear));
            const double moving = 1.5 + (n % 27) * 0.25;
            const auto tap = line.readAllpass (ch, moving, state[ch]);
            CHECK (tap.output == line.read (ch, moving, reference[ch]));
            CHECK (tap.nearer == line.read (ch, std::floor (moving - 1.5) + 1.0, Interpolation::linear));
            line.write (ch, static_cast<float> (n + ch * 100));
        }
        line.advance();
    }
}

TEST_CASE ("Delay Line: history writes match individual samples across multiple wraps")
{
    DelayLine bulk, single;
    bulk.prepare (2, 7);
    single.prepare (2, 7);
    auto audio = test::noise (2, 240);
    for (const int count : { 0, 1, 10, 29, 128, 17 })
    {
        const float* pointers[] { audio[0].data(), audio[1].data() };
        bulk.write ({ pointers, 2, count });
        for (int i = 0; i < count; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
                single.write (ch, pointers[ch][i]);
            single.advance();
        }
        for (int ch = 0; ch < 2; ++ch)
            for (int delay = 1; delay <= 7; ++delay)
                CHECK (bulk.readWhole (ch, delay) == single.readWhole (ch, delay));
    }
}
