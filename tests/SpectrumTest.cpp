// New in plugkit: the tests of test_support's spectra (plugkit/test/Spectrum.h), against a cubic shaper, whose
// harmonics and aliases are known in closed form.

#include "plugkit/test/Signals.h"
#include "plugkit/test/Spectrum.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace plugkit;

namespace
{

// y = x - x^3 / 3. A sine A sin(wn) comes out as (A - A^3/4) sin(wn) + (A^3/12) sin(3wn), the second term aliased
// when 3w is past Nyquist: one harmonic, the third, and nothing else.
std::vector<float> cubic (std::vector<float> x)
{
    for (auto& s : x)
        s = s - s * s * s / 3.0f;
    return x;
}

// The third harmonic's level against the fundamental's, in dB, for a peak of amplitude.
double cubicThirdDb (double amplitude)
{
    return 20.0 * std::log10 ((amplitude * amplitude * amplitude / 12.0) / (amplitude - amplitude * amplitude * amplitude / 4.0));
}

} // namespace

TEST_CASE ("The FFT matches a direct DFT")
{
    const auto length = GENERATE (2, 8, 64, 1024);
    test::Noise white (static_cast<std::uint32_t> (length));
    std::vector<double> samples (static_cast<std::size_t> (length));
    for (auto& x : samples)
        x = white();
    const auto bins = test::fft (samples);
    for (int k = 0; k < length; ++k)
    {
        std::complex<double> sum = 0.0;
        for (int n = 0; n < length; ++n)
            sum += samples[static_cast<std::size_t> (n)] * std::polar (1.0, -2.0 * std::numbers::pi * k * n / length);
        REQUIRE (std::abs (bins[static_cast<std::size_t> (k)] - sum) < 1.0e-9 * length);
    }
}

TEST_CASE ("A bin-centred tone reads its peak in its own bin and nothing elsewhere")
{
    const auto length = GENERATE (1024, test::spectrumLength);
    const int bin = test::toneBin (1000.0, 48000.0, length);
    CHECK (bin % 2 == 1);
    CHECK (std::abs (bin * 48000.0 / length - 1000.0) < 48000.0 / length * 1.5);

    const auto tone = test::binCentredTone (bin, -6.0, 3, length);
    REQUIRE (tone.size() == static_cast<std::size_t> (3 * length));
    // Whole cycles: it ends where the next length would start.
    CHECK (std::abs (tone.back() - test::binCentredTone (bin, -6.0, 1, length)[static_cast<std::size_t> (length - 1)]) < 1.0e-6f);

    const auto spectrum = test::amplitudes (tone, length);
    REQUIRE (spectrum.size() == static_cast<std::size_t> (length / 2 + 1));
    CHECK (std::abs (spectrum[static_cast<std::size_t> (bin)] - test::gainOf (-6.0)) < 1.0e-6);
    CHECK (test::worstAliasDb (spectrum, bin) < -120.0);
    CHECK (test::thdDb (spectrum, bin) < -120.0);
}

TEST_CASE ("Harmonic distortion reads a shaper's in-band harmonics")
{
    // 1 kHz at 48 kHz: the third harmonic, 3 kHz, is in band.
    const double levelDb = GENERATE (-12.0, -6.0, 0.0);
    const double amplitude = test::gainOf (levelDb);
    const int bin = test::toneBin (1000.0, 48000.0);
    const auto spectrum = test::amplitudes (cubic (test::binCentredTone (bin, levelDb)));
    CAPTURE (levelDb);
    CHECK (std::abs (test::harmonicDb (spectrum, bin, 3) - cubicThirdDb (amplitude)) < 0.01);
    CHECK (std::abs (test::thdDb (spectrum, bin) - cubicThirdDb (amplitude)) < 0.01);
    // An odd shape makes no even harmonics, and no alias: every product is in band.
    CHECK (test::harmonicDb (spectrum, bin, 2) < -120.0);
    CHECK (test::worstAliasDb (spectrum, bin) < -120.0);
}

TEST_CASE ("Aliasing reads a harmonic folded back from past Nyquist, which harmonic distortion leaves out")
{
    // 10 kHz at 44.1 kHz: the third harmonic, 30 kHz, folds back to 14.1 kHz, off any harmonic's bin.
    const int bin = test::toneBin (10000.0, 44100.0);
    const auto spectrum = test::amplitudes (cubic (test::binCentredTone (bin, 0.0)));
    const auto folded = static_cast<std::size_t> (test::spectrumLength - 3 * bin);
    REQUIRE (folded % static_cast<std::size_t> (bin) != 0);
    CHECK (std::abs (test::worstAliasDb (spectrum, bin) - cubicThirdDb (1.0)) < 0.01);
    CHECK (std::abs (20.0 * std::log10 (spectrum[folded] / spectrum[static_cast<std::size_t> (bin)]) - cubicThirdDb (1.0)) < 0.01);
    CHECK (test::thdDb (spectrum, bin) < -120.0);
}

TEST_CASE ("A spectrum reads the last length of what it is given, so a block can settle over the first")
{
    const int bin = test::toneBin (1000.0, 48000.0);
    auto tone = test::binCentredTone (bin, 0.0);
    // A click in the first length doesn't reach the spectrum of the second.
    tone[10] = 1.0f;
    CHECK (test::worstAliasDb (test::amplitudes (tone), bin) < -120.0);
}
