#pragma once

// New in plugkit, lifted from comp1's tests/engine/Measure.h (comp1 at 1b33045): the spectra a plugin's DSP tests read
// aliasing and harmonic distortion from. A tone of a whole number of cycles over a power-of-two length is bin-centred,
// so a rectangular window has no leakage and every harmonic and alias lands on a bin of its own. Plain C++, no JUCE.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace plugkit::test
{

// The length of a spectrum, a power of two, unless a test names another.
inline constexpr int spectrumLength = 4096;

// The discrete Fourier transform of a power-of-two count of samples: iterative radix-2, in double.
inline std::vector<std::complex<double>> fft (const std::vector<double>& samples)
{
    const std::size_t n = samples.size();
    std::vector<std::complex<double>> out (n);
    for (std::size_t i = 0, j = 0; i < n; ++i)
    {
        out[j] = samples[i];
        // j is i with its bits reversed: add one to j from the top bit down.
        auto bit = n >> 1;
        for (; bit > 0 && (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j |= bit;
    }
    for (std::size_t size = 2; size <= n; size *= 2)
    {
        const std::size_t half = size / 2;
        for (std::size_t k = 0; k < half; ++k)
        {
            const double angle = -2.0 * std::numbers::pi * static_cast<double> (k) / static_cast<double> (size);
            const std::complex<double> twiddle { std::cos (angle), std::sin (angle) };
            for (std::size_t start = 0; start < n; start += size)
            {
                const auto a = out[start + k], b = out[start + k + half] * twiddle;
                out[start + k] = a + b;
                out[start + k + half] = a - b;
            }
        }
    }
    return out;
}

// The bin of the tone nearest frequency at sampleRate over length samples: an odd one, so, for an odd shape (one with
// only odd harmonics), no alias of a harmonic lands on a harmonic's own bin.
inline int toneBin (double frequency, double sampleRate, int length = spectrumLength)
{
    const auto k = static_cast<int> (std::lround (frequency * length / sampleRate));
    return k % 2 != 0 ? k : k + 1;
}

// A sine of bin whole cycles over length samples, its peak at levelDb, starting at 0, repeated lengths times.
inline std::vector<float> binCentredTone (int bin, double levelDb, int lengths = 2, int length = spectrumLength)
{
    const double amplitude = std::pow (10.0, levelDb / 20.0);
    std::vector<float> tone (static_cast<std::size_t> (lengths * length));
    for (std::size_t n = 0; n < tone.size(); ++n)
        tone[n] = static_cast<float> (amplitude * std::sin (2.0 * std::numbers::pi * bin * static_cast<double> (n) / length));
    return tone;
}

// Each bin's peak amplitude, DC to Nyquist, over the last length samples: a bin-centred sine of peak A reads A in its
// bin. Earlier samples are left out, so a block can settle over them first.
inline std::vector<double> amplitudes (const std::vector<float>& samples, int length = spectrumLength)
{
    const std::vector<double> last (samples.end() - length, samples.end());
    const auto bins = fft (last);
    std::vector<double> out (static_cast<std::size_t> (length / 2 + 1));
    for (std::size_t b = 0; b < out.size(); ++b)
        out[b] = std::abs (bins[b]) * 2.0 / length;
    return out;
}

// The worst alias in dB relative to the fundamental, the tone in bin: the loudest bin that holds no in-band harmonic
// (a multiple of bin). DC counts as one, as no harmonic lands there.
inline double worstAliasDb (const std::vector<double>& spectrum, int bin)
{
    double worst = 0.0;
    for (std::size_t b = 0; b < spectrum.size(); ++b)
        if (b % static_cast<std::size_t> (bin) != 0 || b == 0)
            worst = std::max (worst, spectrum[b]);
    return 20.0 * std::log10 (std::max (worst, 1.0e-300) / spectrum[static_cast<std::size_t> (bin)]);
}

// The level in dB of harmonic (2 for the second, 3 for the third, ...) relative to the fundamental, the tone in bin.
// Only an in-band harmonic, at or under Nyquist, has a bin; one above reads as an alias (worstAliasDb).
inline double harmonicDb (const std::vector<double>& spectrum, int bin, int harmonic)
{
    const auto at = static_cast<std::size_t> (bin) * static_cast<std::size_t> (harmonic);
    return 20.0 * std::log10 (std::max (spectrum.at (at), 1.0e-300) / spectrum[static_cast<std::size_t> (bin)]);
}

// Total harmonic distortion in dB, the tone in bin: the power of every in-band harmonic, the second up to the last at
// or under Nyquist, against the fundamental's. Aliases don't count; worstAliasDb reads them.
inline double thdDb (const std::vector<double>& spectrum, int bin)
{
    double power = 0.0;
    for (auto b = 2 * static_cast<std::size_t> (bin); b < spectrum.size(); b += static_cast<std::size_t> (bin))
        power += spectrum[b] * spectrum[b];
    const double fundamental = spectrum[static_cast<std::size_t> (bin)];
    return 10.0 * std::log10 (std::max (power, 1.0e-300) / (fundamental * fundamental));
}

} // namespace plugkit::test
