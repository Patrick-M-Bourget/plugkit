// New in plugkit: the tests of test_support's modulation readings (plugkit/test/Modulation.h), each against a signal
// with a known answer: steady tones of known frequency, a vibrato of known rate and depth, a glide of known shape, a
// tremolo of known rate and depth, and readings drawn from a known sinusoid.

#include "plugkit/test/Modulation.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

using namespace plugkit;

namespace
{
// A tone whose frequency follows frequencyAt (seconds -> Hz), its phase the running sum of it, with harmonics
// (amplitude 1 / h for harmonic h) up to and including the count given.
template <typename FrequencyAt>
std::vector<float> glidingTone (FrequencyAt frequencyAt, double sampleRate, double seconds, int harmonics = 1, double amplitude = 0.5)
{
    const auto count = static_cast<std::size_t> (std::lround (seconds * sampleRate));
    std::vector<float> tone (count);
    double phase = 0.0;
    for (std::size_t n = 0; n < count; ++n)
    {
        double sum = 0.0;
        for (int h = 1; h <= harmonics; ++h)
            sum += std::sin (h * phase) / h;
        tone[n] = static_cast<float> (amplitude * sum);
        phase += 2.0 * std::numbers::pi * frequencyAt (static_cast<double> (n) / sampleRate) / sampleRate;
    }
    return tone;
}

double worstCents (const std::vector<test::Reading>& track, double frequency)
{
    double worst = 0.0;
    for (const auto& r : track)
        worst = std::max (worst, r.value > 0.0 ? std::abs (test::cents (r.value, frequency)) : 1.0e9);
    return worst;
}
} // namespace

TEST_CASE ("Pitch track: a steady sine reads its frequency within a twentieth of a cent")
{
    for (const double sampleRate : { 44100.0, 48000.0, 96000.0 })
        for (const double frequency : { 82.41, 220.0, 440.0, 1000.0, 1760.0 })
        {
            const auto tone = test::sine (frequency, -6.0, sampleRate, static_cast<int> (0.5 * sampleRate), 0.3);
            const auto track = test::pitchTrack (tone, sampleRate);
            INFO ("fs " << sampleRate << ", " << frequency << " Hz");
            CHECK (track.size() > 50);
            CHECK (worstCents (track, frequency) < 0.05);
        }
}

TEST_CASE ("Pitch track: a tone with harmonics reads its fundamental")
{
    for (const double frequency : { 110.0, 330.0 })
    {
        const auto tone = glidingTone ([=] (double) { return frequency; }, 48000.0, 0.5, 8);
        const auto track = test::pitchTrack (tone, 48000.0);
        INFO (frequency << " Hz");
        CHECK (worstCents (track, frequency) < 0.05);
    }
}

TEST_CASE ("Pitch track: silence reads no tone, and a reading's time is its frame's centre")
{
    const std::vector<float> silence (24000, 0.0f);
    const auto track = test::pitchTrack (silence, 48000.0);
    REQUIRE (! track.empty());
    CHECK (test::voiced (track).empty());

    // A frame is the longest lag (48000 / 60 = 800 samples) twice, and one more: 1601 samples, so the first centre is at
    // 800.5 samples; frames start every 5 ms (240 samples).
    CHECK (std::abs (track[0].seconds - 800.5 / 48000.0) < 1.0e-12);
    CHECK (std::abs (track[1].seconds - track[0].seconds - 0.005) < 1.0e-12);
}

TEST_CASE ("Pitch track: a glide of an octave reads its frequency all the way")
{
    // 220 Hz to 440 Hz over a second, rising evenly in cents.
    const auto frequencyAt = [] (double t) { return 220.0 * std::exp2 (std::clamp (t - 0.25, 0.0, 1.0)); };
    const auto tone = glidingTone (frequencyAt, 48000.0, 1.5);
    const auto track = test::pitchTrack (tone, 48000.0, { 150.0, 1000.0, 0.005 });
    REQUIRE (track.size() > 200);
    double worst = 0.0;
    for (const auto& r : track)
        worst = std::max (worst, std::abs (test::cents (r.value, frequencyAt (r.seconds))));
    // A frame reads the pitch averaged over its 13 ms, and the glide moves 1200 cents a second, so a frame either side
    // of a bend in the glide reads up to a few cents off it.
    CHECK (worst < 5.0);
}

TEST_CASE ("Vibrato: reads a vibrato's rate and depth")
{
    for (const double rate : { 0.5, 5.5, 9.0 })
        for (const double depthCents : { 5.0, 30.0, 100.0 })
        {
            const auto frequencyAt = [=] (double t) { return 440.0 * std::exp2 (depthCents * std::sin (2.0 * std::numbers::pi * rate * t) / 1200.0); };
            const auto tone = glidingTone (frequencyAt, 48000.0, 4.0);
            const auto reading = test::vibrato (test::pitchTrack (tone, 48000.0, { 300.0, 1000.0, 0.002 }));
            INFO (rate << " Hz, " << depthCents << " cents");
            CHECK (std::abs (reading.rate / rate - 1.0) < 0.002);
            // A frame averages the pitch over its 6.7 ms, which reads a fast vibrato a little shallow: under 1.5 % at 9 Hz.
            CHECK (std::abs (reading.depth / depthCents - 1.0) < 0.015);
            CHECK (std::abs (test::cents (reading.mean, 440.0)) < 0.05 * depthCents + 0.01);
        }
}

TEST_CASE ("Envelope: a steady sine reads its peak away from the ends")
{
    // 50 ms in from either end: a 1 kHz sine within 0.2 % of its peak, a 100 Hz one within 2 %.
    for (const auto& [frequency, tolerance] : { std::pair { 1000.0, 0.002 }, std::pair { 100.0, 0.02 } })
    {
        const auto tone = test::sine (frequency, -6.0, 48000.0, 48000);
        const auto magnitude = test::envelope (tone);
        double worst = 0.0;
        for (std::size_t i = 2400; i + 2400 < magnitude.size(); ++i)
            worst = std::max (worst, std::abs (magnitude[i] / test::gainOf (-6.0) - 1.0));
        INFO (frequency << " Hz");
        CHECK (worst < tolerance);
    }
}

TEST_CASE ("Tremolo: reads a tremolo's rate and depth")
{
    for (const double rate : { 2.0, 4.0, 12.0 })
        for (const double depth : { 0.1, 0.5, 0.9 })
        {
            auto tone = test::sine (1000.0, -6.0, 48000.0, 96000);
            for (std::size_t n = 0; n < tone.size(); ++n)
                tone[n] = static_cast<float> (tone[n] * (1.0 + depth * std::sin (2.0 * std::numbers::pi * rate * static_cast<double> (n) / 48000.0)));
            const auto reading = test::tremolo (test::envelopeTrack (tone, 48000.0));
            INFO (rate << " Hz, depth " << depth);
            CHECK (std::abs (reading.rate / rate - 1.0) < 0.001);
            CHECK (std::abs (reading.depth - depth) < 0.005);
            CHECK (std::abs (reading.mean - test::gainOf (-6.0)) < 1.0e-3);
        }
}

TEST_CASE ("Modulation fit: recovers a sinusoid from its readings")
{
    std::vector<test::Reading> readings;
    for (int i = 0; i < 700; ++i)
    {
        const double t = 0.003 * i + 0.0007 * (i % 3); // unevenly spaced, as voiced readings are
        readings.push_back ({ t, 12.0 + 3.5 * std::sin (2.0 * std::numbers::pi * 1.7 * t + 0.4) });
    }
    const auto fit = test::fitModulation (readings);
    CHECK (std::abs (fit.rate - 1.7) < 1.0e-6);
    CHECK (std::abs (fit.depth - 3.5) < 1.0e-6);
    CHECK (std::abs (fit.mean - 12.0) < 1.0e-6);
    CHECK (std::abs (fit.phase - 0.4) < 1.0e-5);
    CHECK (fit.residual < 1.0e-6);
}
