#pragma once

// New in plugkit, lifted from test-support/include/plugkit/test/Spectrum.h (the iterative radix-2 FFT,
// in double, used there to read aliasing and distortion from a spectrum). That file is a test tool, not a
// shared binary, so the copy lives here beside the other audio-thread DSP; it is the same algorithm, not a
// re-derivation. The template is what keeps both worlds honest: the stage runs it in float on the audio
// thread, the tests keep the double reference, and the identity of the algorithm is preserved by sharing
// the exact expressions.
//
// It is deliberately not the UI's analyzer: the UI's AnalyzerSpectrum.h uses JUCE's own juce::dsp::FFT on
// the display thread. Nothing is shared between the two, and no analyzer output is ever read by the
// denoise path.
//
// What it does: a power-of-two forward and inverse radix-2 FFT over fixed-size scratch, plus the Hann
// window the stage applies. No allocation happens in the methods — all scratch is held by the instance, so
// an audio-thread caller constructs once and processes without allocating.
//
// The window convention is chosen so the overlap-add path reconstructs the unchanged signal: a Hann window
// w(i) = 1/2 (1 - cos(2*pi*i/N)) with hop = N/2 sums to exactly 1 for every position (the two windows that
// cover a position are half a window apart, and cos(x) + cos(x + pi) = 0). This is the reason the stage's
// no-noise null check is a bounded RMS error, never an exactness claim — an FFT/OLA path is not an exact
// re-synthesis of the input, and the tests verify the bound, not the equality.

#include <cmath>
#include <complex>
#include <cstdlib>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace plugkit
{

template <typename Scalar>
class SpectralAnalyzer
{
public:
    // size must be a power of two. All scratch is held by the instance; the methods do not allocate.
    explicit SpectralAnalyzer (int size);

    int size() const { return size_; }

    // The Hann window weight at index i, for the overlap-add.
    Scalar windowWeight (int i) const { return window_[static_cast<std::size_t> (i)]; }

    // The forward FFT of `size` real samples: out[k] = sum_j samples[j] * e^(-2*pi*i*j*k/size).
    // No allocation. out must hold size_ complex values.
    void forward (const Scalar* samples, std::complex<Scalar>* out) const;

    // The inverse FFT of `size` complex values: out[i] = (1/size) * sum_k in[k] * e^(+2*pi*i*j*k/size).
    // No allocation. out must hold size_ real values.
    void inverse (const std::complex<Scalar>* in, Scalar* out);

private:
    // The shared butterfly loops: bit-reversal placement is the caller's job. in-place on the given buffer.
    void butterflies (std::complex<Scalar>* buf) const;

    int size_;
    int log2Size_;
    std::vector<Scalar> window_; // size_ Hann weights
    std::vector<std::complex<Scalar>> roots_;
    std::vector<int> bitRev_;    // size_ bit-reversed indices, precomputed
    std::vector<std::complex<Scalar>> inverseScratch_; // size_ scratch for the inverse's conjugate pass
};

template <typename Scalar>
SpectralAnalyzer<Scalar>::SpectralAnalyzer (int size)
    : size_ (size), log2Size_ (0), window_ (static_cast<std::size_t> (size)), bitRev_ (static_cast<std::size_t> (size)), inverseScratch_ (static_cast<std::size_t> (size))
{
    if (size <= 0 || (size & (size - 1)) != 0)
        throw std::invalid_argument ("SpectralAnalyzer size must be a power of two");
    for (int i = 0; i < size; ++i)
        window_[static_cast<std::size_t> (i)] = static_cast<Scalar> (0.5 * (1.0 - std::cos (2.0 * std::numbers::pi * i / size_)));
    // Pack each stage in traversal order. Adjacent butterflies can load
    // adjacent twiddles, including the short stages with large strides.
    roots_.resize (static_cast<std::size_t> (size));
    for (int half = 1; half < size; half *= 2)
        for (int k = 0; k < half; ++k)
        {
            const double angle = -2.0 * std::numbers::pi * (k * (size / (2 * half))) / size;
            roots_[static_cast<std::size_t> (half + k)] = { static_cast<Scalar> (std::cos (angle)), static_cast<Scalar> (std::sin (angle)) };
        }
    int n = size;
    while (n > 1) { n >>= 1; ++log2Size_; }
    for (int i = 0; i < size; ++i)
    {
        int reversed = 0;
        for (int b = 0; b < log2Size_; ++b)
            reversed = (reversed << 1) | ((i >> b) & 1);
        bitRev_[static_cast<std::size_t> (i)] = reversed;
    }
}

template <typename Scalar>
void SpectralAnalyzer<Scalar>::butterflies (std::complex<Scalar>* buf) const
{
    const int n = size_;
    // The first stage always has unity twiddles. Handle the next
    // stage separately so the general loop has at least four lanes.
    if (n == 1) return;
    for (int i = 0; i < n; i += 2)
    {
        const auto a = buf[i], b = buf[i + 1];
        buf[i] = a + b;
        buf[i + 1] = a - b;
    }
    if (n == 2) return;
    for (int i = 0; i < n; i += 4)
    {
        const auto a = buf[i], b = buf[i + 2];
        const auto c = buf[i + 1], d = buf[i + 3] * roots_[3];
        buf[i] = a + b;
        buf[i + 2] = a - b;
        buf[i + 1] = c + d;
        buf[i + 3] = c - d;
    }
    for (int size = 8; size <= n; size *= 2)
    {
        const int half = size / 2;
        for (int start = 0; start < n; start += size)
        {
            for (int k = 0; k < half; ++k)
            {
                const auto twiddle = roots_[static_cast<std::size_t> (half + k)];
                const auto a = buf[static_cast<std::size_t> (start + k)];
                const auto x = buf[static_cast<std::size_t> (start + k + half)];
                // Separate products keep IEEE rounding at the original product boundaries.
                const Scalar rr = x.real() * twiddle.real(), ii = x.imag() * twiddle.imag();
                const Scalar ri = x.real() * twiddle.imag(), ir = x.imag() * twiddle.real();
                const std::complex<Scalar> b { rr - ii, ri + ir };
                buf[static_cast<std::size_t> (start + k)] = a + b;
                buf[static_cast<std::size_t> (start + k + half)] = a - b;
            }
        }
    }
}

template <typename Scalar>
void SpectralAnalyzer<Scalar>::forward (const Scalar* samples, std::complex<Scalar>* out) const
{
    const int n = size_;
    for (int i = 0; i < n; ++i)
        out[static_cast<std::size_t> (bitRev_[static_cast<std::size_t> (i)])] = std::complex<Scalar> (samples[i], static_cast<Scalar> (0.0));
    butterflies (out);
}

template <typename Scalar>
void SpectralAnalyzer<Scalar>::inverse (const std::complex<Scalar>* in, Scalar* out)
{
    const int n = size_;
    // x[j] = (1/n) * sum_k F[k] * e^(+2*pi*i*j*k/n) = Re{ (1/n) * forward(conj(F))[j] }: the same forward
    // algorithm, so the round trip is exact up to the float arithmetic of a real signal.
    auto& scratch = inverseScratch_;
    for (int i = 0; i < n; ++i)
        scratch[static_cast<std::size_t> (bitRev_[static_cast<std::size_t> (i)])] = std::conj (in[static_cast<std::size_t> (i)]);
    butterflies (scratch.data());
    for (int i = 0; i < n; ++i)
        out[i] = std::conj (scratch[static_cast<std::size_t> (i)]).real() / static_cast<Scalar> (n);
}

} // namespace plugkit
