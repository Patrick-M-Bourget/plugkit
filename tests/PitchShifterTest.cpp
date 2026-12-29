// The pitch shifter: a tone comes out at its interval, at every sample rate checked; its level holds within 1 dB over
// whole sweeps at any frequency; its gain never rises above 1, so a loop through it at 100% feedback stays bounded;
// its heads' gains sum to 1; a change of interval glides; and nothing allocates.

#include "plugkit/DelayLine.h"
#include "plugkit/OnePole.h"
#include "plugkit/PitchShifter.h"
#include "plugkit/test/AllocationGuard.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Modulation.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

using namespace plugkit;

namespace
{
// Shifts a mono signal by semitones, the shifter prepared and snapped to them first.
std::vector<float> shifted (std::vector<float> samples, double semitones, double sampleRate, double windowSeconds = PitchShifter::defaultWindowSeconds)
{
    PitchShifter shifter;
    shifter.setSemitones (semitones);
    shifter.setWindowSeconds (windowSeconds);
    shifter.prepare (sampleRate, 1);
    float* channels[] = { samples.data() };
    shifter.process ({ channels, 1, static_cast<int> (samples.size()) });
    return samples;
}

// The median of a pitch track's voiced readings from fromSeconds on: a splice can throw a frame's reading off, the
// median keeps the tone's.
double medianPitch (const std::vector<float>& samples, double sampleRate, double fromSeconds)
{
    std::vector<double> values;
    for (const auto& reading : test::voiced (test::pitchTrack (samples, sampleRate, { .lowest = 60.0, .highest = 2000.0 })))
        if (reading.seconds >= fromSeconds)
            values.push_back (reading.value);
    REQUIRE (values.size() > 10);
    std::nth_element (values.begin(), values.begin() + static_cast<std::ptrdiff_t> (values.size() / 2), values.end());
    return values[values.size() / 2];
}

double rms (const std::vector<float>& samples, std::size_t from, std::size_t count)
{
    double sum = 0.0;
    for (std::size_t i = from; i < from + count; ++i)
        sum += static_cast<double> (samples[i]) * samples[i];
    return std::sqrt (sum / static_cast<double> (count));
}
} // namespace

TEST_CASE ("A tone through the pitch shifter comes out at its interval, within 1%")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const double semitones = GENERATE (-24.0, -12.0, 7.0, 12.0, 24.0);
    CAPTURE (sampleRate, semitones);
    constexpr double frequency = 300.0;
    const auto out = shifted (test::sine (frequency, -6.0, sampleRate, static_cast<int> (sampleRate)), semitones, sampleRate);
    // From a window in, once the line holds the tone.
    const double expected = frequency * std::exp2 (semitones / 12.0);
    CHECK (std::abs (medianPitch (out, sampleRate, 0.15) / expected - 1.0) < 0.01);
}

TEST_CASE ("The pitch shifter keeps a steady tone's level within 1 dB, over whole sweeps, at any frequency")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    const double semitones = GENERATE (-12.0, 7.0, 12.0);
    // Frequencies at which the two heads, half a window apart, read the tone in phase, out of phase and between.
    const double windowSeconds = PitchShifter::defaultWindowSeconds;
    const double inPhase = 30.0 / windowSeconds, outOfPhase = 27.0 / windowSeconds;
    const double frequency = GENERATE_COPY (inPhase, outOfPhase, 0.5 * (inPhase + outOfPhase), 1234.5, 3000.0);
    CAPTURE (sampleRate, semitones, frequency);

    const int length = static_cast<int> (2.0 * sampleRate);
    const auto in = test::sine (frequency, -6.0, sampleRate, length);
    const auto out = shifted (in, semitones, sampleRate);

    // A sweep, a head's whole cycle, takes the window over the rate its delay moves at; measured over as many whole
    // sweeps as fit after the first window.
    const double ratio = std::exp2 (semitones / 12.0);
    const double sweep = windowSeconds * sampleRate / std::abs (1.0 - ratio);
    const auto from = static_cast<std::size_t> (std::ceil (windowSeconds * sampleRate)) + 1;
    const auto sweeps = std::floor (static_cast<double> (static_cast<std::size_t> (length) - from) / sweep);
    REQUIRE (sweeps >= 4.0);
    const auto count = static_cast<std::size_t> (std::lround (sweeps * sweep));
    const double levelDb = 20.0 * std::log10 (rms (out, from, count) / rms (in, from, count));
    CHECK (std::abs (levelDb) < 1.0);
}

TEST_CASE ("The pitch shifter's two heads' gains sum to 1, and each is 0 where it wraps")
{
    // Within rounding: processFrame takes the second head's as 1 less the first's, so the two sum to 1 there.
    CHECK (PitchShifter::headGain (0.0) == 0.0);
    CHECK (PitchShifter::headGain (0.999999) == 0.0);
    CHECK (PitchShifter::headGain (0.5) == 1.0);
    constexpr int steps = 10000;
    for (int n = 0; n < steps; ++n)
    {
        const double position = static_cast<double> (n) / steps;
        const double other = position + 0.5 < 1.0 ? position + 0.5 : position - 0.5;
        const double gain = PitchShifter::headGain (position);
        REQUIRE (gain >= 0.0);
        REQUIRE (gain <= 1.0);
        REQUIRE (std::abs (gain + PitchShifter::headGain (other) - 1.0) < 1.0e-12);
    }
}

TEST_CASE ("The pitch shifter's output never peaks above its input's")
{
    const double semitones = GENERATE (-24.0, -12.0, -5.0, 0.0, 7.0, 12.0, 19.0, 24.0);
    const double windowSeconds = GENERATE (PitchShifter::shortestWindowSeconds, PitchShifter::longestWindowSeconds);
    CAPTURE (semitones, windowSeconds);
    // Full-scale noise, and the sign flipping every sample (Nyquist), where a read between samples overshoots if any.
    auto noise = test::noise (1, 48000, 3)[0];
    for (auto& sample : noise)
        sample = sample >= 0.0f ? 1.0f : -1.0f;
    std::vector<float> nyquist (48000);
    for (std::size_t i = 0; i < nyquist.size(); ++i)
        nyquist[i] = i % 2 == 0 ? 1.0f : -1.0f;
    CHECK (test::samplePeak ({ shifted (noise, semitones, 48000.0, windowSeconds) }) <= 1.0);
    CHECK (test::samplePeak ({ shifted (nyquist, semitones, 48000.0, windowSeconds) }) <= 1.0);
}

TEST_CASE ("A loop through the pitch shifter at 100% feedback stays bounded for 10 seconds")
{
    const double semitones = GENERATE (-12.0, 12.0, 24.0);
    CAPTURE (semitones);
    constexpr double sampleRate = 48000.0;
    constexpr int delay = 2400;
    DelayLine line;
    line.prepare (2, delay);
    PitchShifter shifter;
    shifter.setSemitones (semitones);
    shifter.prepare (sampleRate, 2);
    const auto highCut = onePole (8000.0, sampleRate);
    OnePoleState cut[2] {};

    // A burst of full-scale noise, then nothing: each echo goes round through the shifter and a high cut at 100%.
    const auto burst = test::noise (2, 4800, 9);
    const int length = static_cast<int> (10.0 * sampleRate);
    double peakBefore = 0.0, peakLastSecond = 0.0;
    for (int i = 0; i < length; ++i)
    {
        float frame[2];
        for (int ch = 0; ch < 2; ++ch)
            frame[ch] = line.read (ch, delay, Interpolation::linear);
        shifter.processFrame (frame);
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            const double back = cut[c].lowPass (highCut, frame[ch]);
            const double in = i < 4800 ? burst[c][static_cast<std::size_t> (i)] : 0.0;
            const auto written = static_cast<float> (in + back);
            REQUIRE (std::isfinite (written));
            line.write (ch, written);
            auto& peak = i < length - static_cast<int> (sampleRate) ? peakBefore : peakLastSecond;
            peak = std::max (peak, static_cast<double> (std::abs (written)));
        }
        line.advance();
    }
    // Nothing in the loop adds gain: each echo is at most the burst plus the echo before it, and once the burst has
    // ended the loop never peaks above what it held before.
    CHECK (peakBefore <= 2.0);
    CHECK (peakLastSecond <= peakBefore);
}

TEST_CASE ("A change of interval glides, and settles on the new ratio")
{
    PitchShifter shifter;
    shifter.prepare (48000.0, 2);
    CHECK (shifter.currentRatio() == 1.0);
    shifter.setSemitones (12.0);
    float frame[2] {};
    shifter.processFrame (frame);
    CHECK (shifter.currentRatio() > 1.0);
    CHECK (shifter.currentRatio() < 1.01);
    for (int n = 0; n < 9600 && shifter.currentRatio() != 2.0; ++n)
        shifter.processFrame (frame);
    CHECK (shifter.currentRatio() == 2.0);

    // Out of range, it holds at the range's end; snap() jumps there.
    shifter.setSemitones (-40.0);
    shifter.snap();
    CHECK (shifter.currentRatio() == 0.25);
}

TEST_CASE ("The pitch shifter at 0 semitones delays by 1 sample and half its window, held to its range")
{
    // At 0 semitones the ratio is 1, so the heads never sweep and the first head's gain is 0: the second head reads
    // 1 sample and half the window behind the input, so an impulse comes out at 1 + w / 2, w the clamped window in
    // samples. Out of range it is clamped to the range's ends.
    const std::pair<double, int> cases[] { { 0.001, 481 }, { 0.06, 1441 }, { 0.5, 2401 } };
    for (const auto& [asked, index] : cases)
    {
        CAPTURE (asked);
        const auto out = shifted (test::impulse (4000), 0.0, 48000.0, asked);
        CHECK (out[static_cast<std::size_t> (index)] == 1.0f);
        int nonZero = 0;
        for (const auto sample : out)
            if (sample != 0.0f)
                ++nonZero;
        CHECK (nonZero == 1);
    }

    // Snapped to a new window, the shifter jumps there instead of gliding: the impulse comes out at 481.
    PitchShifter shifter;
    shifter.prepare (48000.0, 1);
    shifter.setWindowSeconds (0.02);
    shifter.snap();
    auto impulse = test::impulse (4000);
    float* channels[] = { impulse.data() };
    shifter.process ({ channels, 1, static_cast<int> (impulse.size()) });
    CHECK (impulse[481] == 1.0f);
    int nonZero = 0;
    for (const auto sample : impulse)
        if (sample != 0.0f)
            ++nonZero;
    CHECK (nonZero == 1);
}

TEST_CASE ("The pitch shifter is reset as if freshly prepared")
{
    // Reset empties the line and puts the heads at the start of their sweeps, keeping the interval, so a shifter
    // reset after a second of audio is the same as one freshly prepared.
    PitchShifter afterReset;
    afterReset.setSemitones (7.0);
    afterReset.prepare (48000.0, 1);
    auto audio = test::sine (440.0, -6.0, 48000.0, 48000);
    float* channels[] = { audio.data() };
    afterReset.process ({ channels, 1, static_cast<int> (audio.size()) });
    afterReset.reset();

    PitchShifter fresh;
    fresh.setSemitones (7.0);
    fresh.prepare (48000.0, 1);

    const auto noise = test::noise (1, 12000, 11)[0];
    auto resetOut = noise, freshOut = noise;
    float* resetChannels[] = { resetOut.data() };
    afterReset.process ({ resetChannels, 1, static_cast<int> (resetOut.size()) });
    float* freshChannels[] = { freshOut.data() };
    fresh.process ({ freshChannels, 1, static_cast<int> (freshOut.size()) });
    CHECK (resetOut == freshOut);
    CHECK (afterReset.currentRatio() == std::exp2 (7.0 / 12.0));
}


TEST_CASE ("The pitch shifter keeps its channels apart, frame by frame as in a block")
{
    constexpr double sampleRate = 48000.0;
    const auto tone = test::sine (440.0, -6.0, sampleRate, 24000);
    test::Channels block { tone, std::vector<float> (tone.size()) };
    PitchShifter byBlock, byFrame;
    for (auto* shifter : { &byBlock, &byFrame })
    {
        shifter->setSemitones (7.0);
        shifter->prepare (sampleRate, 2);
    }
    float* channels[] = { block[0].data(), block[1].data() };
    byBlock.process ({ channels, 2, static_cast<int> (tone.size()) });

    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        float frame[2] { tone[i], 0.0f };
        byFrame.processFrame (frame);
        REQUIRE (frame[0] == block[0][i]);
        REQUIRE (frame[1] == block[1][i]);
        REQUIRE (frame[1] == 0.0f);
    }
    CHECK (test::samplePeak ({ block[0] }) > 0.3);
}

TEST_CASE ("Pushing unheard pitch frames preserves the next shifted read across glides")
{
    PitchShifter reference, intermittent;
    for (auto* shifter : { &reference, &intermittent })
        shifter->prepare (48000.0, 2);
    const auto audio = test::noise (2, 12000, 53);
    for (std::size_t i = 0; i < audio[0].size(); ++i)
    {
        if (i == 500 || i == 6500)
            for (auto* shifter : { &reference, &intermittent })
            {
                shifter->setSemitones (i == 500 ? 7.0 : -12.0);
                shifter->setWindowSeconds (i == 500 ? 0.04 : 0.08);
            }
        float expected[2] { audio[0][i], audio[1][i] };
        float frame[2] { expected[0], expected[1] };
        reference.processFrame (expected);
        if (i < 5000 || (i >= 6000 && i % 3 == 0))
            intermittent.pushFrame (frame);
        else
        {
            intermittent.processFrame (frame);
            REQUIRE (frame[0] == expected[0]);
            REQUIRE (frame[1] == expected[1]);
        }
    }
}

TEST_CASE ("The pitch shifter allocates nothing once prepared")
{
    PitchShifter shifter;
    shifter.prepare (96000.0, 2);
    auto audio = test::noise (2, 9600, 4);
    float* channels[] = { audio[0].data(), audio[1].data() };
    test::AllocationGuard guard;
    shifter.setSemitones (19.0);
    shifter.setWindowSeconds (0.08);
    shifter.process ({ channels, 2, 9600 });
    float frame[2] { 0.5f, -0.5f };
    shifter.processFrame (frame);
    shifter.pushFrame (frame);
    shifter.reset();
    CHECK (guard.allocations() == 0);
}
