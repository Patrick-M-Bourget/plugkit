#pragma once

// New in plugkit, lifted from plugkit's Limiter.h (its High Quality estimator, from comp1's engine/src/Limiter.h at
// 754016a): the true-peak estimator's design and its reading of a window of samples, shared by the Limiter, the
// two-stage limiter's true-peak catch and the loudness meter's true peak.
//
// A true peak is the loudest the audio reaches between its samples once a converter rebuilds it (ITU-R BS.1770, annex
// 2). The estimator reads it at Factor points per sample: the sample itself and Factor - 1 points between it and the
// next, each a Kaiser-windowed sinc of Taps taps whose cutoff is the host's Nyquist, normalised to unity at DC. It
// delays by half its length at every sample rate.

#include "plugkit/Bessel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace plugkit::truepeak
{

// The estimator's phases, designed once for a Factor, Taps and the window's beta.
template <int Factor, int Taps>
class Interpolator
{
public:
    static constexpr int factor = Factor;
    static constexpr int taps = Taps;
    // The sample a window's estimate is for: the window's middle, so the estimator delays by this many samples.
    static constexpr int delay = Taps / 2;

    explicit Interpolator (double beta)
    {
        constexpr int half = Taps / 2;
        for (int p = 1; p < Factor; ++p)
        {
            const auto phase = static_cast<std::size_t> (p - 1);
            double total = 0.0;
            for (int j = 0; j < Taps; ++j)
            {
                const double t = static_cast<double> (p) / Factor - (j + 1 - half);
                const double u = t / half;
                const double window = plugkit::besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - u * u))) / plugkit::besselI0 (beta);
                auto& c = phasesByTap[static_cast<std::size_t> (j)][phase];
                c = std::sin (std::numbers::pi * t) / (std::numbers::pi * t) * window;
                total += c;
            }
            double gain = 0.0;
            for (auto& tap : phasesByTap)
            {
                auto& c = tap[phase];
                c /= total;
                gain += std::abs (c);
            }
            mostGain = std::max (mostGain, gain);
        }
    }

    // The loudest of the sample at the middle of the Taps samples from window (window[delay - 1]) and the points
    // between it and the next. Where no point can pass floor, the most any could read instead, which is at or under
    // floor, for less work: a caller that only asks whether the peak passes floor (a gain computer's aim, or a meter's
    // peak so far) gets the same answer.
    double peak (const double* window, double floor) const
    {
        // Independent lanes avoid a long serial maximum over the full window.
        constexpr int lanes = Taps % 4 == 0 ? 4 : 1;
        std::array<double, lanes> peaks {};
        for (int j = 0; j < Taps; j += lanes)
            for (int k = 0; k < lanes; ++k)
            {
                auto& lane = peaks[static_cast<std::size_t> (k)];
                lane = std::max (lane, std::abs (window[j + k]));
            }
        const double loudest = *std::max_element (peaks.begin(), peaks.end());
        if (loudest * mostGain <= floor)
            return loudest * mostGain;
        // Each tap contributes to independent phase accumulators. Keeping the
        // phases together lets the compiler vectorise while preserving tap order.
        std::array<double, Factor - 1> sums {};
        for (std::size_t j = 0; j < phasesByTap.size(); ++j)
            for (std::size_t p = 0; p < sums.size(); ++p)
                sums[p] += phasesByTap[j][p] * window[j];
        double result = std::abs (window[delay - 1]);
        for (double sum : sums)
            result = std::max (result, std::abs (sum));
        return result;
    }

    // The most any point reads of samples up to 1 in magnitude: a phase's taps' magnitudes summed, the largest.
    double mostReading() const { return mostGain; }

private:
    std::array<std::array<double, Factor - 1>, Taps> phasesByTap {};
    double mostGain = 1.0;
};

// The estimator the Limiter, the two-stage limiter's catch and the loudness meter share: 8 points a sample, 48 taps,
// beta 6 (comp1's dyn-lab: TRUE_PEAK_FACTOR, TRUE_PEAK_TAPS and TRUE_PEAK_BETA). Designed once, as the program
// starts: a namespace-scope variable, not a function's static, whose first use would take a lock on the audio thread.
using Estimator = Interpolator<8, 48>;
inline constexpr double estimatorBeta = 6.0;
inline const Estimator sharedEstimator { estimatorBeta };

inline const Estimator& estimator() { return sharedEstimator; }

// One channel's latest Taps samples, written twice so they always sit in a row: push a sample, then window() reads
// them, oldest first. Allocates nothing.
template <int Taps>
class History
{
public:
    void reset()
    {
        samples.fill (0.0);
        position = 0;
    }

    void push (double sample)
    {
        samples[static_cast<std::size_t> (position)] = samples[static_cast<std::size_t> (position + Taps)] = sample;
        position = position + 1 == Taps ? 0 : position + 1;
    }

    // The latest Taps samples, oldest first.
    const double* window() const { return samples.data() + position; }

private:
    std::array<double, 2 * Taps> samples {};
    int position = 0;
};

// A true-peak meter for up to a fixed number of channels: each sample in, it reads the estimate for the sample
// Estimator::delay ago, the loudest of every channel, and keeps the largest since it was last taken. Allocates nothing
// after prepare().
class Meter
{
public:
    void prepare (int numChannels)
    {
        histories.assign (static_cast<std::size_t> (std::max (numChannels, 0)), {});
        reset();
    }

    void reset()
    {
        for (auto& h : histories)
            h.reset();
        held = 0.0;
    }

    // One sample of every channel, linear.
    void process (const float* const* channels, int numChannels, int numSamples)
    {
        const auto& e = estimator();
        const int count = std::min (numChannels, static_cast<int> (histories.size()));
        for (int i = 0; i < numSamples; ++i)
            for (int ch = 0; ch < count; ++ch)
            {
                auto& h = histories[static_cast<std::size_t> (ch)];
                h.push (static_cast<double> (channels[ch][i]));
                const double reading = e.peak (h.window(), held);
                held = std::max (held, reading);
            }
    }

    // The largest true peak, linear, since prepare(), reset() or the last take(), which starts it again from 0.
    double take()
    {
        const double peak = held;
        held = 0.0;
        return peak;
    }

    double peak() const { return held; }

private:
    std::vector<History<Estimator::taps>> histories;
    double held = 0.0;
};

} // namespace plugkit::truepeak
