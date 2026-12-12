// The Detection EQ, ported from comp1's tests/engine/DetectionEqTest.cpp (comp1 at 754016a): its response measured on
// the detection stage's own signal, where comp1 listened through its Engine's Detection Audition. The rows that need
// comp1's Engine (the output left alone, a high-pass that stops the compressor reacting) stay in comp1. New here: a
// change glides, and allocations.

#include "plugkit/Detection.h"
#include "plugkit/ShapeDesign.h"
#include "plugkit/test/AllocationGuard.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <string>
#include <vector>

using namespace plugkit;
using namespace plugkit::dynamics;

namespace
{

// A steady sine of amplitude at frequency, seconds long.
std::vector<float> tone (double amplitude, double frequency, double sampleRate, double seconds)
{
    std::vector<float> samples (static_cast<std::size_t> (seconds * sampleRate));
    const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
    for (std::size_t n = 0; n < samples.size(); ++n)
        samples[n] = static_cast<float> (amplitude * std::sin (w * static_cast<double> (n)));
    return samples;
}

// The amplitude of the sine at frequency in the samples from `from` on: least squares fits a sine and a cosine at
// frequency to them, which is exact for a pure tone however many periods they hold.
double fittedAmplitude (const std::vector<float>& samples, double frequency, double sampleRate, std::size_t from)
{
    const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
    double ss = 0.0, sc = 0.0, cc = 0.0, ys = 0.0, yc = 0.0;
    for (std::size_t n = from; n < samples.size(); ++n)
    {
        const double s = std::sin (w * static_cast<double> (n)), c = std::cos (w * static_cast<double> (n));
        const double y = samples[n];
        ss += s * s;
        sc += s * c;
        cc += c * c;
        ys += y * s;
        yc += y * c;
    }
    const double det = ss * cc - sc * sc;
    return std::hypot ((ys * cc - yc * sc) / det, (yc * ss - ys * sc) / det);
}

// input through a detection stage with Detection Source Internal, in pieces of a run: the signal a mono main channel
// follows. setEq, when given, runs before each piece: it is handed the piece's first sample and may change the EQ.
template <typename SetEq>
std::vector<float> detected (const std::vector<float>& input, const DetectionEq& eq, double sampleRate, SetEq setEq)
{
    DetectionStage stage;
    stage.prepare (sampleRate, 1, runSamples);
    stage.setDetectionEq (eq, true);
    std::vector<float> output;
    output.reserve (input.size());
    for (std::size_t start = 0; start < input.size(); start += runSamples)
    {
        setEq (stage, start);
        const int size = static_cast<int> (std::min<std::size_t> (runSamples, input.size() - start));
        const float* channels[] = { input.data() + start };
        const auto detection = stage.process ({ channels, 1, size }, nullptr);
        output.insert (output.end(), detection.channelFollowedBy (0), detection.channelFollowedBy (0) + size);
    }
    return output;
}

std::vector<float> detected (const std::vector<float>& input, const DetectionEq& eq, double sampleRate)
{
    return detected (input, eq, sampleRate, [] (DetectionStage&, std::size_t) {});
}

constexpr double toneAmplitude = 0.5;

// The detection signal's level in dB, against the input's, for a steady sine at frequency, measured over the last
// measureSeconds, once settleSeconds have let every filter settle.
double detectedGainDb (const DetectionEq& eq, double sampleRate, double frequency)
{
    constexpr double settleSeconds = 1.0, measureSeconds = 0.25;
    const auto output = detected (tone (toneAmplitude, frequency, sampleRate, settleSeconds + measureSeconds), eq, sampleRate);
    const auto from = static_cast<std::size_t> (settleSeconds * sampleRate);
    return 20.0 * std::log10 (fittedAmplitude (output, frequency, sampleRate, from) / toneAmplitude);
}

// The product of plugkit's design responses over the bands that are on, in dB.
double designedGainDb (const DetectionEq& eq, double sampleRate, double frequency)
{
    std::complex<double> h = 1.0;
    for (const auto* band : { &eq.highPass, &eq.lowPass, &eq.freeBand })
        if (band->on)
            h *= responseAt (designBand (band->filter, sampleRate), frequency, sampleRate);
    return 20.0 * std::log10 (std::abs (h));
}

// Frequencies from 20 Hz to 0.45 x Nyquist, a sixth of an octave apart, the top one included.
std::vector<double> measuredFrequencies (double sampleRate)
{
    const double top = 0.45 * sampleRate / 2.0;
    std::vector<double> frequencies;
    for (double f = 20.0; f < top; f *= std::pow (2.0, 1.0 / 6.0))
        frequencies.push_back (f);
    frequencies.push_back (top);
    return frequencies;
}

// Within this of plugkit's design response, where the design passes at least floorDb: deeper than that a float
// signal's rounding is louder than what the filter lets through, so there it must only stay under floorDb.
constexpr double toleranceDb = 0.05, floorDb = -80.0;

struct Case
{
    std::string name;
    DetectionEq eq;
};

DetectionEq highPass (double frequency, double slope)
{
    DetectionEq eq;
    eq.highPass.on = true;
    eq.highPass.filter.frequency = frequency;
    eq.highPass.filter.slope = slope;
    return eq;
}

DetectionEq lowPass (double frequency, double slope)
{
    DetectionEq eq;
    eq.lowPass.on = true;
    eq.lowPass.filter.frequency = frequency;
    eq.lowPass.filter.slope = slope;
    return eq;
}

DetectionEq freeBand (Shape shape, double frequency, double gain, double q)
{
    DetectionEq eq;
    eq.freeBand.on = true;
    eq.freeBand.filter.shape = shape;
    eq.freeBand.filter.frequency = frequency;
    eq.freeBand.filter.gain = gain;
    eq.freeBand.filter.q = q;
    return eq;
}

DetectionEq allThree()
{
    auto eq = freeBand (Shape::Bell, 2000.0, -12.0, 4.0);
    eq.highPass = highPass (80.0, 24.0).highPass;
    eq.lowPass = lowPass (8000.0, 18.0).lowPass;
    return eq;
}

const std::vector<Case>& cases()
{
    static const std::vector<Case> all {
        { "high-pass 100 Hz, 6 dB/oct", highPass (100.0, 6.0) },
        { "high-pass 100 Hz, 48 dB/oct", highPass (100.0, 48.0) },
        { "high-pass 200 Hz, 96 dB/oct", highPass (200.0, 96.0) },
        { "low-pass 5 kHz, 12 dB/oct", lowPass (5000.0, 12.0) },
        { "low-pass 2 kHz, 36 dB/oct", lowPass (2000.0, 36.0) },
        { "Bell 1 kHz, +9 dB, Q 2", freeBand (Shape::Bell, 1000.0, 9.0, 2.0) },
        { "Low Shelf 300 Hz, -6 dB, Q 0.7", freeBand (Shape::LowShelf, 300.0, -6.0, 0.7) },
        { "High Shelf 3 kHz, +6 dB, Q 1", freeBand (Shape::HighShelf, 3000.0, 6.0, 1.0) },
        { "all three", allThree() },
    };
    return all;
}

} // namespace

TEST_CASE ("The detection signal's response is plugkit's design response of the Detection EQ bands that are on", "[response]")
{
    const auto& c = GENERATE (from_range (cases()));
    const double sampleRate = GENERATE (44100.0, 96000.0, 192000.0);
    CAPTURE (c.name, sampleRate);
    for (const double f : measuredFrequencies (sampleRate))
    {
        const double designed = designedGainDb (c.eq, sampleRate, f);
        const double measured = detectedGainDb (c.eq, sampleRate, f);
        CAPTURE (f, designed, measured);
        if (designed >= floorDb)
            CHECK (std::abs (measured - designed) < toleranceDb);
        else
            CHECK (measured < floorDb + toleranceDb);
    }
}

TEST_CASE ("With every Detection EQ band off, the detection signal is its source bit for bit, whatever the bands hold")
{
    const auto input = tone (toneAmplitude, 440.0, 48000.0, 0.1);
    auto off = allThree();
    off.highPass.on = off.lowPass.on = off.freeBand.on = false;
    CHECK (detected (input, off, 48000.0) == input);
    CHECK (detected (input, DetectionEq {}, 48000.0) == input);
    CHECK (detected (input, allThree(), 48000.0) != input);
}

TEST_CASE ("A Detection EQ change glides: a band switched on fades in, and a gain change moves smoothly to the new level")
{
    const double sampleRate = 48000.0, frequency = 1000.0;
    const auto input = tone (toneAmplitude, frequency, sampleRate, 0.5);
    const auto changeAt = static_cast<std::size_t> (0.1 * sampleRate);
    const auto boosted = freeBand (Shape::Bell, frequency, 12.0, 1.0);
    const auto changed = [&] (const DetectionEq& from, const DetectionEq& to) {
        return detected (input, from, sampleRate, [&] (DetectionStage& stage, std::size_t start) {
            if (start == changeAt)
                stage.setDetectionEq (to, false);
        });
    };
    auto quieter = boosted;
    quieter.freeBand.filter.gain = -12.0;

    for (const auto& [from, to] : { std::pair { DetectionEq {}, boosted }, std::pair { boosted, quieter } })
    {
        const auto output = changed (from, to);
        // Nothing moves before the change, and by the end the detection signal is the new setting's.
        CHECK (std::equal (output.begin(), output.begin() + static_cast<std::ptrdiff_t> (changeAt), detected (input, from, sampleRate).begin()));
        const double endDb = 20.0 * std::log10 (fittedAmplitude (output, frequency, sampleRate, static_cast<std::size_t> (0.4 * sampleRate)) / toneAmplitude);
        CHECK (std::abs (endDb - designedGainDb (to, sampleRate, frequency)) < toleranceDb);
        // It takes the glide time to get there, with no step: no sample moves further from the one before than a
        // full-scale tone at the louder setting can.
        const double halfway = 20.0 * std::log10 (fittedAmplitude ({ output.begin() + static_cast<std::ptrdiff_t> (changeAt), output.begin() + static_cast<std::ptrdiff_t> (changeAt + 96) }, frequency, sampleRate, 0) / toneAmplitude);
        CHECK (std::abs (halfway - designedGainDb (to, sampleRate, frequency)) > 1.0);
        const double louder = std::pow (10.0, 12.0 / 20.0) * toneAmplitude;
        const double steepest = louder * 2.0 * std::numbers::pi * frequency / sampleRate;
        for (std::size_t n = changeAt; n + 1 < output.size(); ++n)
        {
            CAPTURE (n);
            REQUIRE (std::abs (output[n + 1] - output[n]) <= steepest * 1.01);
        }
    }
}

TEST_CASE ("A band switched on or off crossfades: the detection signal leaves what it was gradually, not with the new filter's start")
{
    // A 100 Hz tone and a steep high-pass at 1 kHz, which takes it about 160 dB down: switched at once, the new filter
    // would start from silence and ring.
    const double sampleRate = 48000.0, frequency = 100.0;
    const auto input = tone (toneAmplitude, frequency, sampleRate, 0.3);
    const auto changeAt = static_cast<std::size_t> (0.1 * sampleRate);
    const auto steep = highPass (1000.0, 96.0);
    for (const auto& [from, to] : { std::pair { DetectionEq {}, steep }, std::pair { steep, DetectionEq {} } })
    {
        const auto before = detected (input, from, sampleRate);
        const auto output = detected (input, from, sampleRate, [&] (DetectionStage& stage, std::size_t start) {
            if (start == changeAt)
                stage.setDetectionEq (to, false);
        });
        // A millisecond in, the crossfade has barely begun: the signal is still within 1% of full scale of what it was.
        for (std::size_t n = changeAt; n < changeAt + 48; ++n)
        {
            CAPTURE (n);
            REQUIRE (std::abs (output[n] - before[n]) <= 0.01f);
        }
        const auto end = static_cast<std::size_t> (0.2 * sampleRate);
        const double endDb = 20.0 * std::log10 (fittedAmplitude (output, frequency, sampleRate, end) / toneAmplitude);
        // Then it is the new setting's: under floorDb with the high-pass on, the tone itself with it off.
        if (to.highPass.on)
            CHECK (endDb < floorDb);
        else
            CHECK (std::abs (endDb) < toleranceDb);
    }
}

TEST_CASE ("The Detection EQ never allocates once prepared, while it glides or crossfades")
{
    const auto input = tone (toneAmplitude, 440.0, 48000.0, 0.01);
    std::vector<float> left (runSamples), right (runSamples);
    float* channels[] = { left.data(), right.data() };
    DetectionEqStage eq;
    eq.prepare (48000.0);
    eq.setTarget (DetectionEq {}, true);

    test::AllocationGuard guard;
    for (int run = 0; run < 512; ++run)
    {
        if (run % 100 == 0)
            eq.setTarget (run % 200 == 0 ? allThree() : highPass (300.0, 96.0), false);
        std::copy_n (input.begin(), runSamples, left.begin());
        std::copy_n (input.begin(), runSamples, right.begin());
        eq.process (channels, 2, runSamples);
    }
    CHECK (guard.allocations() == 0);
}
