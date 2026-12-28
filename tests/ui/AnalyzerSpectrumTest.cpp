// Copied from eq1's tests/plugin/AnalyzerSpectrumTest.cpp (eq1 at dbb1127), against plugkit::ui.

#include "plugkit/ui/AnalyzerSpectrum.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using plugkit::ui::AnalyzerResolution;
using plugkit::ui::AnalyzerSpeed;
using plugkit::ui::AnalyzerSpectrum;

namespace
{
constexpr double sampleRate = 48000.0;

// Feeds seconds of the sum of sines (frequency, amplitude) to the spectrum, as the editor does at
// 60 fps, and lets it settle.
void play (AnalyzerSpectrum& spectrum, std::vector<std::pair<double, double>> sines, double seconds, AnalyzerSpeed speed)
{
    const int perFrame = static_cast<int> (sampleRate / 60.0);
    std::vector<float> block (static_cast<size_t> (perFrame));
    static long n = 0;
    for (int frame = 0; frame < static_cast<int> (seconds * 60.0); ++frame)
    {
        for (auto& s : block)
        {
            double sum = 0.0;
            for (auto [frequency, amplitude] : sines)
                sum += amplitude * std::sin (2.0 * std::numbers::pi * frequency * static_cast<double> (n) / sampleRate);
            s = static_cast<float> (sum);
            ++n;
        }
        spectrum.push (block.data(), perFrame);
        spectrum.update (1.0 / 60.0, speed);
    }
}
} // namespace

TEST_CASE ("A full-scale sine shows at 0 dB at its Frequency, and the rest of the spectrum far below")
{
    const auto resolution = GENERATE (AnalyzerResolution::low, AnalyzerResolution::medium, AnalyzerResolution::high,
                                      AnalyzerResolution::maximum);
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, resolution);
    play (spectrum, { { 1000.0, 1.0 } }, 3.0, AnalyzerSpeed::fast);

    CAPTURE (static_cast<int> (resolution));
    // Between FFT bins a Hann window reads up to 1.5 dB low.
    CHECK_THAT (spectrum.levelDb (spectrum.peakNear (1000.0), 0.0), WithinAbs (0.0, 1.5));
    CHECK (spectrum.levelDb (100.0, 0.0) < -60.0);
    CHECK (spectrum.levelDb (10000.0, 0.0) < -60.0);
}

TEST_CASE ("Analyzer Tilt tilts the display around 1 kHz and nothing else")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { 300.0, 0.5 }, { 3000.0, 0.5 } }, 2.0, AnalyzerSpeed::fast);

    for (double f : { 100.0, 300.0, 1000.0, 3000.0, 12000.0 })
    {
        CAPTURE (f);
        CHECK_THAT (spectrum.levelDb (f, 4.5) - spectrum.levelDb (f, 0.0), WithinAbs (4.5 * std::log2 (f / 1000.0), 1.0e-9));
    }
}

TEST_CASE ("Higher resolution separates tones that a lower one merges")
{
    const auto dipBetweenTones = [] (AnalyzerResolution resolution) {
        AnalyzerSpectrum spectrum;
        spectrum.prepare (sampleRate, resolution);
        play (spectrum, { { 150.0, 0.5 }, { 180.0, 0.5 } }, 3.0, AnalyzerSpeed::fast);
        const double peaks = std::min (spectrum.levelDb (spectrum.peakNear (150.0), 0.0), spectrum.levelDb (spectrum.peakNear (180.0), 0.0));
        return peaks - spectrum.levelDb (165.0, 0.0);
    };
    CHECK (dipBetweenTones (AnalyzerResolution::maximum) > 20.0);
    CHECK (dipBetweenTones (AnalyzerResolution::low) < 3.0);
}

TEST_CASE ("A faster speed follows a new signal sooner")
{
    const auto levelAfterOneTenth = [] (AnalyzerSpeed speed) {
        AnalyzerSpectrum spectrum;
        spectrum.prepare (sampleRate, AnalyzerResolution::medium);
        play (spectrum, { { 1000.0, 1.0e-4 } }, 3.0, speed);
        play (spectrum, { { 1000.0, 1.0 } }, 0.1, speed);
        return spectrum.levelDb (1000.0, 0.0);
    };
    const AnalyzerSpeed speeds[] = { AnalyzerSpeed::verySlow, AnalyzerSpeed::slow, AnalyzerSpeed::medium, AnalyzerSpeed::fast,
                                     AnalyzerSpeed::veryFast };
    for (size_t i = 1; i < std::size (speeds); ++i)
    {
        CAPTURE (i);
        CHECK (levelAfterOneTenth (speeds[i]) > levelAfterOneTenth (speeds[i - 1]) + 1.0);
    }
    CHECK_THAT (levelAfterOneTenth (AnalyzerSpeed::veryFast), WithinAbs (0.0, 2.0));
}

TEST_CASE ("When the tap stops sending audio, the spectrum falls away at its speed rather than freezing")
{
    // A disconnected Sidechain sends nothing, and its spectrum must not go on showing the last kick.
    // It holds for a quarter second first, longer than a host's largest blocks take to arrive.
    const auto levelAfterSilence = [] (AnalyzerSpeed speed, double seconds) {
        AnalyzerSpectrum spectrum;
        spectrum.prepare (sampleRate, AnalyzerResolution::medium);
        play (spectrum, { { 1000.0, 1.0 } }, 3.0, speed);
        for (int frame = 0; frame < static_cast<int> (seconds * 60.0); ++frame)
            spectrum.update (1.0 / 60.0, speed);
        return spectrum.levelDb (1000.0, 0.0);
    };
    CHECK (levelAfterSilence (AnalyzerSpeed::fast, 0.2) > -3.0);
    CHECK (levelAfterSilence (AnalyzerSpeed::fast, 2.0) < -40.0);
    CHECK (levelAfterSilence (AnalyzerSpeed::slow, 0.5) > levelAfterSilence (AnalyzerSpeed::fast, 0.5) + 5.0);
}

TEST_CASE ("A host sending audio in large blocks, fewer than one per frame, gives a steady spectrum")
{
    // 8192 samples at 48 kHz arrive about once every ten 60 fps frames.
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    constexpr int framesPerBlock = 10;
    std::vector<float> block (8192);
    long n = 0;
    double lowest = 0.0;
    for (int frame = 0; frame < 4 * 60; ++frame)
    {
        if (frame % framesPerBlock == 0)
        {
            for (auto& s : block)
                s = static_cast<float> (std::sin (2.0 * std::numbers::pi * 1000.0 * static_cast<double> (n++) / sampleRate));
            spectrum.push (block.data(), static_cast<int> (block.size()));
        }
        spectrum.update (1.0 / 60.0, AnalyzerSpeed::veryFast);
        if (frame >= 60)
            lowest = std::min (lowest, spectrum.levelDb (1000.0, 0.0));
    }
    CHECK (lowest > -3.0);
}

TEST_CASE ("The peak near a Frequency is the top of the spectrum around it")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::high);
    play (spectrum, { { 1234.0, 0.3 }, { 5000.0, 0.3 } }, 2.0, AnalyzerSpeed::fast);

    CHECK_THAT (spectrum.peakNear (1100.0), WithinRel (1234.0, 0.01));
    CHECK_THAT (spectrum.peakNear (5400.0), WithinRel (5000.0, 0.01));
}

TEST_CASE ("Resolution's FFT size follows the sample rate, so bins stay the same width in Hz")
{
    CHECK (AnalyzerSpectrum::fftSize (44100.0, AnalyzerResolution::low) == 1024);
    CHECK (AnalyzerSpectrum::fftSize (48000.0, AnalyzerResolution::maximum) == 8192);
    CHECK (AnalyzerSpectrum::fftSize (96000.0, AnalyzerResolution::medium) == 4096);
    CHECK (AnalyzerSpectrum::fftSize (192000.0, AnalyzerResolution::high) == 16384);
}

TEST_CASE ("With no peak within reach, the peak near a Frequency is that Frequency")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::high);
    // Rising all the way across the sixth of an octave around 1 kHz: its top is an edge, not a peak.
    play (spectrum, { { 1500.0, 1.0 } }, 2.0, AnalyzerSpeed::fast);

    CHECK (spectrum.peakNear (1000.0) == 1000.0);
}

TEST_CASE ("Peak Hold holds a short burst's unsmoothed level, even at Very Slow, then falls at 6 dB/s")
{
    // On an FFT bin, so the burst reads its full level.
    const double frequency = 43.0 * sampleRate / AnalyzerSpectrum::fftSize (sampleRate, AnalyzerResolution::medium);
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { frequency, 1.0e-4 } }, 1.0, AnalyzerSpeed::verySlow);
    play (spectrum, { { frequency, 1.0 } }, 0.1, AnalyzerSpeed::verySlow);

    CHECK_THAT (spectrum.heldLevelDb (frequency, 0.0), WithinAbs (0.0, 0.5));
    // The smoothed spectrum has barely moved toward it.
    CHECK (spectrum.levelDb (frequency, 0.0) < -10.0);

    // The burst leaves the FFT's frame within 2048 samples, 43 ms; from there the line falls.
    play (spectrum, { { frequency, 1.0e-4 } }, 1.0, AnalyzerSpeed::verySlow);
    CHECK_THAT (spectrum.heldLevelDb (frequency, 0.0), WithinAbs (-6.0 * (1.0 - 2048.0 / sampleRate), 0.5));
    play (spectrum, { { frequency, 1.0e-4 } }, 1.0, AnalyzerSpeed::verySlow);
    CHECK_THAT (spectrum.heldLevelDb (frequency, 0.0), WithinAbs (-6.0 * (2.0 - 2048.0 / sampleRate), 0.5));
    CHECK (spectrum.heldLevelDb (frequency, 0.0) > spectrum.levelDb (frequency, 0.0));
}

TEST_CASE ("Analyzer Tilt moves Peak Hold as it moves the spectrum")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { 300.0, 0.5 }, { 3000.0, 0.5 } }, 1.0, AnalyzerSpeed::medium);

    for (double f : { 100.0, 300.0, 1000.0, 3000.0, 12000.0 })
    {
        CAPTURE (f);
        CHECK_THAT (spectrum.heldLevelDb (f, 4.5) - spectrum.heldLevelDb (f, 0.0), WithinAbs (4.5 * std::log2 (f / 1000.0), 1.0e-9));
    }
}

TEST_CASE ("When the tap goes silent, Peak Hold falls away rather than resting at a level")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { 1000.0, 1.0 } }, 0.5, AnalyzerSpeed::medium);
    // 6 dB/s takes it below the deepest Analyzer range, 120 dB, within 21 seconds.
    for (int frame = 0; frame < 25 * 60; ++frame)
        spectrum.update (1.0 / 60.0, AnalyzerSpeed::medium);
    CHECK (spectrum.heldLevelDb (1000.0, 0.0) < -120.0);
}

TEST_CASE ("Peak Hold starts afresh when cleared or prepared again")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { 1000.0, 1.0 } }, 0.5, AnalyzerSpeed::medium);
    REQUIRE (spectrum.heldLevelDb (1000.0, 0.0) > -3.0);
    spectrum.clearPeakHold();
    CHECK (spectrum.heldLevelDb (1000.0, 0.0) < -120.0);

    play (spectrum, { { 1000.0, 1.0 } }, 0.5, AnalyzerSpeed::medium);
    REQUIRE (spectrum.heldLevelDb (1000.0, 0.0) > -3.0);
    spectrum.prepare (sampleRate, AnalyzerResolution::high);
    CHECK (spectrum.heldLevelDb (1000.0, 0.0) < -120.0);
}

TEST_CASE ("Forgetting what was shown starts the spectrum and Peak Hold from silence, and keeps the samples pushed")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    play (spectrum, { { 1000.0, 1.0 } }, 2.0, AnalyzerSpeed::fast);
    REQUIRE (spectrum.levelDb (1000.0, 0.0) > -3.0);
    REQUIRE (spectrum.heldLevelDb (1000.0, 0.0) > -3.0);

    spectrum.forgetShown();
    CHECK (spectrum.levelDb (1000.0, 0.0) < -120.0);
    CHECK (spectrum.heldLevelDb (1000.0, 0.0) < -120.0);

    // The next update analyses the samples pushed before: the tone, at its full level in Peak Hold,
    // and risen from silence by one frame at the speed in the shown spectrum, not held at its old level.
    spectrum.update (1.0 / 60.0, AnalyzerSpeed::fast);
    const double peak = spectrum.peakNear (1000.0);
    CHECK (spectrum.heldLevelDb (peak, 0.0) > -3.0);
    const double oneFrame = 10.0 * std::log10 (1.0 - std::exp (-(1.0 / 60.0) / 0.1)); // Fast's 100 ms
    CHECK_THAT (spectrum.levelDb (peak, 0.0) - spectrum.heldLevelDb (peak, 0.0), WithinAbs (oneFrame, 0.01));
}

namespace
{
std::vector<float> fullScaleSine (int count)
{
    std::vector<float> samples (static_cast<size_t> (count));
    for (int n = 0; n < count; ++n)
        samples[n] = static_cast<float> (std::sin (2.0 * std::numbers::pi * 1000.0 * static_cast<double> (n) / sampleRate));
    return samples;
}
} // namespace

TEST_CASE ("The Analyzer FFT size steps up just past 50 kHz and 100 kHz, and a level between two bins is read in power")
{
    CHECK (AnalyzerSpectrum::fftSize (50000.0, AnalyzerResolution::low) == 1024);
    CHECK (AnalyzerSpectrum::fftSize (50001.0, AnalyzerResolution::low) == 2048);
    CHECK (AnalyzerSpectrum::fftSize (100000.0, AnalyzerResolution::maximum) == 16384);
    CHECK (AnalyzerSpectrum::fftSize (100001.0, AnalyzerResolution::maximum) == 32768);

    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    const auto sine = fullScaleSine (4096);
    spectrum.push (sine.data(), 4096);
    spectrum.update (0.25, AnalyzerSpeed::veryFast);

    const double l40 = spectrum.levelDb (937.5, 0.0);
    const double l41 = spectrum.levelDb (960.9375, 0.0);
    const double between = spectrum.levelDb (943.359375, 0.0);
    REQUIRE (l41 - l40 > 6.0);
    CHECK_THAT (between, WithinAbs (10.0 * std::log10 (0.75 * std::pow (10.0, l40 / 10.0) + 0.25 * std::pow (10.0, l41 / 10.0)), 1.0e-9));
}

TEST_CASE ("The Analyzer holds the last audio for exactly a quarter second, and an empty block is not audio")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::medium);
    const auto sine = fullScaleSine (4096);
    spectrum.push (sine.data(), 4096);
    spectrum.update (0.25, AnalyzerSpeed::veryFast);
    CHECK (spectrum.levelDb (1000.0, 0.0) > -3.0);
    spectrum.update (0.25, AnalyzerSpeed::veryFast);
    CHECK (spectrum.levelDb (1000.0, 0.0) > -3.0);
    spectrum.update (0.25, AnalyzerSpeed::veryFast);
    CHECK (spectrum.levelDb (1000.0, 0.0) < -30.0);

    AnalyzerSpectrum spectrum2;
    spectrum2.prepare (sampleRate, AnalyzerResolution::medium);
    const auto sine2 = fullScaleSine (4096);
    spectrum2.push (sine2.data(), 4096);
    spectrum2.update (0.25, AnalyzerSpeed::veryFast);
    spectrum2.update (0.25, AnalyzerSpeed::veryFast);
    spectrum2.push (sine2.data(), 0);
    spectrum2.update (0.25, AnalyzerSpeed::veryFast);
    CHECK (spectrum2.levelDb (1000.0, 0.0) < -30.0);
    spectrum2.push (sine2.data(), 1);
    spectrum2.update (0.25, AnalyzerSpeed::veryFast);
    CHECK (spectrum2.levelDb (1000.0, 0.0) > -3.0);
}

TEST_CASE ("The Analyzer retains the last partial window through zero blocks and wakes from digital silence")
{
    AnalyzerSpectrum spectrum;
    spectrum.prepare (sampleRate, AnalyzerResolution::low);
    const auto size = AnalyzerSpectrum::fftSize (sampleRate, AnalyzerResolution::low);
    std::vector<float> block (static_cast<size_t> (size + 1), 0.0f);
    block.back() = 1.0f;
    spectrum.push (block.data(), size + 1);
    block.back() = 0.0f;
    spectrum.push (block.data(), size / 2 - 1);
    spectrum.update (0.01, AnalyzerSpeed::fast);
    const auto initial = spectrum.levelDb (1500.0, 0.0);
    REQUIRE (initial > -100.0);
    spectrum.update (0.01, AnalyzerSpeed::fast);
    CHECK (spectrum.levelDb (1500.0, 0.0) > initial);

    // Clear the smoothed levels but leave the cached estimate in place.
    spectrum.forgetShown();
    spectrum.push (block.data(), size / 2 + 1);
    spectrum.update (0.01, AnalyzerSpeed::fast);
    CHECK (spectrum.heldLevelDb (1500.0, 0.0) < -190.0);
    block[0] = 1.0f;
    spectrum.push (block.data(), size / 2);
    spectrum.update (0.01, AnalyzerSpeed::fast);
    CHECK_THAT (spectrum.levelDb (1500.0, 0.0), WithinAbs (initial, 1.0e-9));
}
