#pragma once

// New in plugkit: what a test of a modulation or pitch effect reads off its output. A tone's pitch over time (a
// vibrato, a pitch bend, a shifter's output), its amplitude envelope over time (a tremolo), and a sinusoid fitted to
// either, which gives a modulation's rate and depth. Each reads audio already rendered, so it allocates only outside
// the block it measures. Plain C++, no JUCE.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <iterator>
#include <limits>
#include <numbers>
#include <vector>

namespace plugkit::test
{

// A reading at a time: seconds from the first sample, and its value.
struct Reading
{
    double seconds = 0.0;
    double value = 0.0;
};

// How far frequency is above reference, in cents (100 to a semitone).
inline double cents (double frequency, double reference) { return 1200.0 * std::log2 (frequency / reference); }

// --- Pitch over time ----------------------------------------------------------------------------------------------

// What a pitch track looks for: the lowest and highest frequency (Hz) it can read, and the hop between frames
// (seconds). A frame reads the period over twice the lowest frequency's period, so a lower lowest makes each frame longer.
struct PitchRange
{
    double lowest = 60.0;
    double highest = 2000.0;
    double hopSeconds = 0.005;
};

// A tone's frequency (Hz) over time, by YIN (de Cheveigne and Kawahara, 2002): in each frame, the lag at which the tone
// best repeats itself by its cumulative mean normalised difference, refined between lags by the cosine a sine's
// difference follows there, so a steady
// sine reads its frequency within a twentieth of a cent. A reading's time is its frame's centre. A frame with no
// tone in range (silence, noise) reads 0.
inline std::vector<Reading> pitchTrack (const std::vector<float>& samples, double sampleRate, const PitchRange& range = {})
{
    const int shortestLag = std::max (2, static_cast<int> (std::floor (sampleRate / range.highest)));
    const int longestLag = static_cast<int> (std::ceil (sampleRate / range.lowest));
    const int window = longestLag;
    const int frameLength = window + longestLag + 1;
    const int hop = std::max (1, static_cast<int> (std::lround (range.hopSeconds * sampleRate)));
    const int count = static_cast<int> (samples.size());

    std::vector<Reading> track;
    std::vector<double> difference (static_cast<std::size_t> (longestLag + 2));
    std::vector<double> normalised (difference.size());
    for (int start = 0; start + frameLength <= count; start += hop)
    {
        const float* x = samples.data() + start;
        double energy = 0.0;
        for (int j = 0; j < window; ++j)
            energy += static_cast<double> (x[j]) * x[j];

        Reading reading { (start + 0.5 * frameLength) / sampleRate, 0.0 };
        if (energy > 1.0e-20)
        {
            for (int lag = 1; lag <= longestLag + 1; ++lag)
            {
                double sum = 0.0;
                for (int j = 0; j < window; ++j)
                {
                    const double d = static_cast<double> (x[j]) - static_cast<double> (x[j + lag]);
                    sum += d * d;
                }
                difference[static_cast<std::size_t> (lag)] = sum;
            }
            double running = 0.0;
            normalised[0] = 1.0;
            for (int lag = 1; lag <= longestLag + 1; ++lag)
            {
                running += difference[static_cast<std::size_t> (lag)];
                normalised[static_cast<std::size_t> (lag)] = running > 0.0 ? difference[static_cast<std::size_t> (lag)] * lag / running : 1.0;
            }

            // The first dip under 0.1 from the shortest lag, followed down to its own minimum; else the deepest dip.
            int best = -1;
            for (int lag = shortestLag; lag <= longestLag; ++lag)
                if (normalised[static_cast<std::size_t> (lag)] < 0.1)
                {
                    while (lag + 1 <= longestLag && normalised[static_cast<std::size_t> (lag + 1)] < normalised[static_cast<std::size_t> (lag)])
                        ++lag;
                    best = lag;
                    break;
                }
            if (best < 0)
            {
                best = shortestLag;
                for (int lag = shortestLag; lag <= longestLag; ++lag)
                    if (normalised[static_cast<std::size_t> (lag)] < normalised[static_cast<std::size_t> (best)])
                        best = lag;
                if (normalised[static_cast<std::size_t> (best)] > 0.35) // no tone in this frame
                    best = -1;
            }

            if (best > 0)
            {
                const double before = difference[static_cast<std::size_t> (best - 1)];
                const double at = difference[static_cast<std::size_t> (best)];
                const double after = difference[static_cast<std::size_t> (best + 1)];
                // Near its minimum the difference of a sine is A - B cos (w (lag - period)), so the period is where
                // that cosine through the three lags around the best bottoms out, w being 2 pi over the period; w is
                // first taken from the best lag, then from the period it gives.
                const double curve = before - 2.0 * at + after;
                double shift = 0.0;
                if (curve > 0.0)
                    for (int pass = 0; pass < 2; ++pass)
                    {
                        const double w = 2.0 * std::numbers::pi / (best + shift);
                        shift = std::clamp (std::atan ((before - after) * (1.0 - std::cos (w)) / (std::sin (w) * curve)) / w, -0.5, 0.5);
                    }
                reading.value = sampleRate / (best + shift);
            }
        }
        track.push_back (reading);
    }
    return track;
}

// The readings that found a tone: those that aren't 0.
inline std::vector<Reading> voiced (const std::vector<Reading>& track)
{
    std::vector<Reading> found;
    std::copy_if (track.begin(), track.end(), std::back_inserter (found), [] (const Reading& r) { return r.value > 0.0; });
    return found;
}

// --- Amplitude over time ------------------------------------------------------------------------------------------

// The discrete Fourier transform of a power-of-two count of complex samples, in place: iterative radix-2, in double.
// inverse runs it backwards, scaled by 1 / n.
inline void fftInPlace (std::vector<std::complex<double>>& data, bool inverse)
{
    const std::size_t n = data.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        auto bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j |= bit;
        if (i < j)
            std::swap (data[i], data[j]);
    }
    for (std::size_t size = 2; size <= n; size *= 2)
    {
        const double angle = (inverse ? 2.0 : -2.0) * std::numbers::pi / static_cast<double> (size);
        for (std::size_t start = 0; start < n; start += size)
            for (std::size_t k = 0; k < size / 2; ++k)
            {
                const std::complex<double> twiddle = std::polar (1.0, angle * static_cast<double> (k));
                const auto a = data[start + k], b = data[start + k + size / 2] * twiddle;
                data[start + k] = a + b;
                data[start + k + size / 2] = a - b;
            }
    }
    if (inverse)
        for (auto& value : data)
            value /= static_cast<double> (n);
}

// A tone's amplitude envelope, one value per sample: the magnitude of its analytic signal (the tone with a Hilbert
// transform as its imaginary part), so a sine of peak A reads A at every sample, however its amplitude moves (as long
// as the movement is far slower than the tone). Near either end it rings against the zero padding around the audio,
// the error falling with the number of the tone's cycles from the end: a 1 kHz sine reads within 0.2 % of its peak 50 ms
// in, a 100 Hz one within 2 %. A test measures away from the ends.
inline std::vector<double> envelope (const std::vector<float>& samples)
{
    std::size_t n = 1;
    while (n < 2 * samples.size())
        n *= 2;
    std::vector<std::complex<double>> spectrum (n);
    for (std::size_t i = 0; i < samples.size(); ++i)
        spectrum[i] = static_cast<double> (samples[i]);
    fftInPlace (spectrum, false);
    // Keep DC and Nyquist, double the positive frequencies, clear the negative ones.
    for (std::size_t k = 1; k < n / 2; ++k)
        spectrum[k] *= 2.0;
    for (std::size_t k = n / 2 + 1; k < n; ++k)
        spectrum[k] = 0.0;
    fftInPlace (spectrum, true);

    std::vector<double> magnitude (samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i)
        magnitude[i] = std::abs (spectrum[i]);
    return magnitude;
}

// The envelope's readings every hopSeconds, from fromSeconds to toSeconds (by default, 50 ms in from either end).
inline std::vector<Reading> envelopeTrack (const std::vector<float>& samples, double sampleRate, double hopSeconds = 0.001,
                                           double fromSeconds = 0.05, double toSeconds = -1.0)
{
    const auto magnitude = envelope (samples);
    const double end = toSeconds < 0.0 ? static_cast<double> (samples.size()) / sampleRate - 0.05 : toSeconds;
    std::vector<Reading> track;
    for (double t = fromSeconds; t <= end; t += hopSeconds)
    {
        const auto i = static_cast<std::size_t> (std::lround (t * sampleRate));
        if (i < magnitude.size())
            track.push_back ({ static_cast<double> (i) / sampleRate, magnitude[i] });
    }
    return track;
}

// --- A modulation's rate and depth --------------------------------------------------------------------------------

// A sinusoid fitted to readings: value = mean + depth sin (2 pi rate t + phase).
struct Modulation
{
    double rate = 0.0;  // Hz
    double depth = 0.0; // the peak deviation from the mean, in the readings' unit
    double mean = 0.0;
    double phase = 0.0; // radians
    double residual = 0.0; // the RMS of what the sinusoid leaves, in the readings' unit
};

namespace detail
{
// The least-squares fit of mean + a cos (w t) + b sin (w t) to the readings at one rate.
inline Modulation fitAt (const std::vector<Reading>& readings, double rate)
{
    const double w = 2.0 * std::numbers::pi * rate;
    double m[3][3] {}, v[3] {};
    for (const auto& r : readings)
    {
        const double basis[3] { 1.0, std::cos (w * r.seconds), std::sin (w * r.seconds) };
        for (int i = 0; i < 3; ++i)
        {
            v[i] += basis[i] * r.value;
            for (int j = 0; j < 3; ++j)
                m[i][j] += basis[i] * basis[j];
        }
    }
    // Gaussian elimination with partial pivoting on the 3 x 3 normal equations.
    int order[3] { 0, 1, 2 };
    for (int col = 0; col < 3; ++col)
    {
        int pivot = col;
        for (int row = col + 1; row < 3; ++row)
            if (std::abs (m[order[row]][col]) > std::abs (m[order[pivot]][col]))
                pivot = row;
        std::swap (order[col], order[pivot]);
        for (int row = col + 1; row < 3; ++row)
        {
            const double factor = m[order[row]][col] / m[order[col]][col];
            for (int k = col; k < 3; ++k)
                m[order[row]][k] -= factor * m[order[col]][k];
            v[order[row]] -= factor * v[order[col]];
        }
    }
    double x[3] {};
    for (int col = 2; col >= 0; --col)
    {
        double sum = v[order[col]];
        for (int k = col + 1; k < 3; ++k)
            sum -= m[order[col]][k] * x[k];
        x[col] = sum / m[order[col]][col];
    }

    Modulation fit { rate, std::hypot (x[1], x[2]), x[0], std::atan2 (x[1], x[2]), 0.0 };
    double squares = 0.0;
    for (const auto& r : readings)
    {
        const double e = r.value - (x[0] + x[1] * std::cos (w * r.seconds) + x[2] * std::sin (w * r.seconds));
        squares += e * e;
    }
    fit.residual = std::sqrt (squares / static_cast<double> (readings.size()));
    return fit;
}
} // namespace detail

// The sinusoid that best fits the readings, its rate searched from lowestRate to highestRate (Hz): a log grid of 400
// rates, then a golden-section search around the best. The readings should span a few cycles of the slowest rate.
inline Modulation fitModulation (const std::vector<Reading>& readings, double lowestRate = 0.05, double highestRate = 20.0)
{
    if (readings.size() < 4)
        return {};
    constexpr int steps = 400;
    const double ratio = std::pow (highestRate / lowestRate, 1.0 / steps);
    double bestRate = lowestRate;
    double bestResidual = std::numeric_limits<double>::infinity();
    for (int i = 0; i <= steps; ++i)
    {
        const double rate = lowestRate * std::pow (ratio, i);
        const double residual = detail::fitAt (readings, rate).residual;
        if (residual < bestResidual)
        {
            bestResidual = residual;
            bestRate = rate;
        }
    }

    double low = std::max (lowestRate, bestRate / ratio), high = std::min (highestRate, bestRate * ratio);
    const double golden = (std::sqrt (5.0) - 1.0) / 2.0;
    for (int i = 0; i < 80; ++i)
    {
        const double a = high - golden * (high - low), b = low + golden * (high - low);
        if (detail::fitAt (readings, a).residual < detail::fitAt (readings, b).residual)
            high = b;
        else
            low = a;
    }
    return detail::fitAt (readings, 0.5 * (low + high));
}

// A vibrato's rate (Hz) and depth (cents, the peak deviation either way) read from a pitch track: the voiced readings
// in cents from their mean, with a sinusoid fitted. mean is the centre frequency in Hz.
inline Modulation vibrato (const std::vector<Reading>& track, double lowestRate = 0.05, double highestRate = 20.0)
{
    const auto found = voiced (track);
    if (found.empty())
        return {};
    double logSum = 0.0;
    for (const auto& r : found)
        logSum += std::log2 (r.value);
    const double centre = std::exp2 (logSum / static_cast<double> (found.size()));

    std::vector<Reading> inCents;
    for (const auto& r : found)
        inCents.push_back ({ r.seconds, cents (r.value, centre) });
    auto fit = fitModulation (inCents, lowestRate, highestRate);
    fit.mean = centre * std::exp2 (fit.mean / 1200.0);
    return fit;
}

// A tremolo's rate (Hz) and depth read from an envelope track: depth as a fraction of the mean amplitude, so an
// envelope of m (1 + d sin) reads d; mean is m.
inline Modulation tremolo (const std::vector<Reading>& envelopeReadings, double lowestRate = 0.05, double highestRate = 20.0)
{
    auto fit = fitModulation (envelopeReadings, lowestRate, highestRate);
    fit.depth = fit.mean > 0.0 ? fit.depth / fit.mean : 0.0;
    fit.residual = fit.mean > 0.0 ? fit.residual / fit.mean : 0.0;
    return fit;
}

} // namespace plugkit::test
