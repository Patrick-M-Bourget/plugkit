#pragma once

// New in plugkit, lifted from comp1's tests/engine/Measure.h (comp1 at 1b33045) and eq1's tests/engine/Measure.h (eq1
// at dbb1127): how a plugin's DSP tests run a block and measure what comes out. Block cuts, impulse and step responses,
// magnitude and phase at a frequency, levels and peaks (the true peak by a reference interpolator), a step's timing,
// clicks and how far two outputs differ. Plain C++, no JUCE: a block is driven through a callable, so any engine fits.
// The spectra (aliasing and harmonic distortion) are in Spectrum.h, the signals in Signals.h.

#include "plugkit/test/Signals.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <concepts>
#include <cstddef>
#include <numbers>
#include <optional>
#include <vector>

namespace plugkit::test
{

// --- Running a block ----------------------------------------------------------------------------------------------

// Host block sizes, from a sample at a time to large, with odd sizes that cut a 16-sample run grid part-way.
inline const std::vector<std::vector<int>>& blockCuts()
{
    static const std::vector<std::vector<int>> cuts { { 512 }, { 1 }, { 7 }, { 16 }, { 17, 3, 64, 1000 }, { 4096 }, { 33, 1, 15, 128 } };
    return cuts;
}

// Runs audio through process in place, cut into blocks of the sizes given, in turn and repeating. process takes
// (float* const* channels, int numChannels, int numSamples), as a host's callback does, and keeps its own state.
template <typename Process>
    requires std::invocable<Process&, float* const*, int, int>
void processInBlocks (Process&& process, Channels& audio, const std::vector<int>& blockSizes = { 512 })
{
    const int numSamples = audio.empty() ? 0 : static_cast<int> (audio.front().size());
    std::vector<float*> pointers (audio.size());
    for (int start = 0, block = 0; start < numSamples; ++block)
    {
        const int count = std::min (blockSizes[static_cast<std::size_t> (block) % blockSizes.size()], numSamples - start);
        for (std::size_t ch = 0; ch < audio.size(); ++ch)
            pointers[ch] = audio[ch].data() + start;
        process (pointers.data(), static_cast<int> (pointers.size()), count);
        start += count;
    }
}

// The response to a unit impulse of a mono block, run until it has decayed: in blocks of 4096, stopping after the first
// block whose peak is under a billionth of the response's peak so far, or at 2^22 samples. process takes
// (float* samples, int numSamples) and processes them in place, keeping its state from one call to the next.
template <typename Process>
    requires std::invocable<Process&, float*, int>
std::vector<float> impulseResponse (Process&& process)
{
    constexpr int blockSize = 4096;
    constexpr std::size_t maxLength = std::size_t { 1 } << 22;

    std::vector<float> response;
    std::vector<float> block (blockSize);
    float peak = 0.0f;

    while (response.size() < maxLength)
    {
        std::fill (block.begin(), block.end(), 0.0f);
        if (response.empty())
            block[0] = 1.0f;

        process (block.data(), blockSize);
        response.insert (response.end(), block.begin(), block.end());

        float blockPeak = 0.0f;
        for (float s : block)
            blockPeak = std::max (blockPeak, std::abs (s));
        peak = std::max (peak, blockPeak);

        if (response.size() > blockSize && blockPeak < peak * 1.0e-9f)
            break;
    }
    return response;
}

// The response to a unit step of a mono block, numSamples long, played in blocks of blockSize. process as for
// impulseResponse.
template <typename Process>
    requires std::invocable<Process&, float*, int>
std::vector<float> stepResponse (Process&& process, int numSamples, int blockSize = 512)
{
    auto samples = step (numSamples);
    for (int start = 0; start < numSamples; start += blockSize)
        process (samples.data() + start, std::min (blockSize, numSamples - start));
    return samples;
}

// --- Frequency response, from an impulse response -----------------------------------------------------------------

// An impulse response's value at frequency (Hz), by direct DFT, in double.
inline std::complex<double> responseAt (const std::vector<float>& response, double frequency, double sampleRate)
{
    const double w = 2.0 * std::numbers::pi * frequency / sampleRate;
    const std::complex<double> step = std::polar (1.0, -w);
    std::complex<double> rotation = 1.0;
    std::complex<double> sum = 0.0;
    for (float s : response)
    {
        sum += static_cast<double> (s) * rotation;
        rotation *= step;
    }
    return sum;
}

// Magnitude in dB of an impulse response at frequency (Hz), by direct DFT.
inline double magnitudeDb (const std::vector<float>& response, double frequency, double sampleRate)
{
    return 20.0 * std::log10 (std::abs (responseAt (response, frequency, sampleRate)));
}

// Phase in radians, wrapped to +/-pi, of an impulse response at frequency (Hz), by direct DFT.
inline double phase (const std::vector<float>& response, double frequency, double sampleRate)
{
    return std::arg (responseAt (response, frequency, sampleRate));
}

// Log-spaced frequencies from 10 Hz up to and including Nyquist.
inline std::vector<double> frequenciesUpToNyquist (double sampleRate, int count)
{
    std::vector<double> frequencies;
    const double nyquist = sampleRate / 2.0;
    for (int i = 0; i < count; ++i)
        frequencies.push_back (10.0 * std::pow (nyquist / 10.0, i / double (count - 1)));
    return frequencies;
}

// --- Levels and peaks ---------------------------------------------------------------------------------------------

// The loudest sample of every channel, linear.
inline double samplePeak (const Channels& audio)
{
    double peak = 0.0;
    for (const auto& channel : audio)
        for (const float sample : channel)
            peak = std::max (peak, static_cast<double> (std::abs (sample)));
    return peak;
}

// The true peak of every channel, linear, by a 16x reference: each channel interpolated at 16 points per sample by a
// Kaiser-windowed sinc (beta 10) 64 samples long, its cutoff the host's Nyquist. Written apart from any block's own
// estimator, which it measures. It reads silence before the audio, and stops at the last sample whose interpolation
// reads nothing past the end, where the audio would go on. From sample from on, when given, with the audio before it
// heard.
inline double truePeak (const Channels& audio, int from = 0)
{
    constexpr int factor = 16, taps = 64, half = taps / 2;
    constexpr double beta = 10.0;
    const auto besselI0 = [] (double x) {
        double total = 1.0, term = 1.0;
        for (int k = 1; term > 1.0e-17 * total; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            total += term;
        }
        return total;
    };
    static const auto phases = [&besselI0] {
        std::vector<std::vector<double>> all;
        for (int p = 1; p < factor; ++p)
        {
            std::vector<double> kernel;
            for (int j = 1 - half; j <= half; ++j)
            {
                const double t = static_cast<double> (p) / factor - j;
                const double u = t / half;
                const double window = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - u * u))) / besselI0 (beta);
                kernel.push_back (std::sin (std::numbers::pi * t) / (std::numbers::pi * t) * window);
            }
            double total = 0.0;
            for (const double c : kernel)
                total += c;
            for (double& c : kernel)
                c /= total;
            all.push_back (kernel);
        }
        return all;
    }();
    // The most any phase can make of samples up to 1 in magnitude: a segment whose window peaks at w can read no more
    // than w times it, so one that can't pass the peak found so far is skipped, which changes nothing it returns.
    static const double mostGain = [] {
        double most = 0.0;
        for (const auto& kernel : phases)
        {
            double sum = 0.0;
            for (const double c : kernel)
                sum += std::abs (c);
            most = std::max (most, sum);
        }
        return most;
    }();
    double peak = 0.0;
    std::vector<double> padded;
    for (const auto& channel : audio)
    {
        const auto length = static_cast<int> (channel.size());
        // half samples of silence before, the channel, then half more, so every window reads in range.
        padded.assign (static_cast<std::size_t> (length + taps), 0.0);
        for (int n = 0; n < length; ++n)
            padded[static_cast<std::size_t> (n + half)] = channel[static_cast<std::size_t> (n)];
        for (int m = from; m + half < length; ++m)
        {
            const double* window = padded.data() + m + 1; // x[m + 1 - half] to x[m + half]
            peak = std::max (peak, std::abs (window[half - 1]));
            double loudest = 0.0;
            for (int j = 0; j < taps; ++j)
                loudest = std::max (loudest, std::abs (window[j]));
            if (loudest * mostGain <= peak)
                continue;
            for (const auto& kernel : phases)
            {
                double sum = 0.0;
                for (int j = 0; j < taps; ++j)
                    sum += kernel[static_cast<std::size_t> (j)] * window[j];
                peak = std::max (peak, std::abs (sum));
            }
        }
    }
    return peak;
}

// The gain in dB a block gave each sample: how far output is over input (negative when under).
inline std::vector<double> gainDb (const std::vector<float>& input, const std::vector<float>& output)
{
    std::vector<double> gain;
    for (std::size_t i = 0; i < input.size(); ++i)
        gain.push_back (20.0 * std::log10 (static_cast<double> (output[i]) / static_cast<double> (input[i])));
    return gain;
}

// --- A step's timing ----------------------------------------------------------------------------------------------

// The fractions of a move the timing tests read: one time constant (1 - 1/e), and ninety percent, ln 10 of them.
inline constexpr double oneTimeConstant = 1.0 - 0.36787944117144233;
inline constexpr double ninetyPercent = 0.9;

// How far of the way a value may move and still count as held, for crossings(): over float's rounding of a level read
// off float samples (about 1e-6 dB), under the first step of a slow move.
inline constexpr double heldWithin = 1.0e-6;

// The samples a value took, from the first one at the new level (values[from]), to move each fraction of the way from
// start to end, and the samples before it first moved more than heldWithin of the way. sixtyThree and ninety are empty
// when it never got there.
struct Crossings
{
    std::optional<int> sixtyThree, ninety;
    int held = -1;
};

inline Crossings crossings (const std::vector<double>& values, double start, double end, std::size_t from = 0)
{
    Crossings c;
    for (int n = 1; from + static_cast<std::size_t> (n) <= values.size() && ! c.ninety; ++n)
    {
        const double moved = (values[from + static_cast<std::size_t> (n - 1)] - start) / (end - start);
        if (c.held < 0 && moved > heldWithin)
            c.held = n - 1;
        if (! c.sixtyThree && moved >= oneTimeConstant)
            c.sixtyThree = n;
        if (! c.ninety && moved >= ninetyPercent)
            c.ninety = n;
    }
    return c;
}

// --- Clicks -------------------------------------------------------------------------------------------------------

// How much sharper the sharpest corner of a tone's output is, from sample from on, than a pure sine of toneFrequency
// at the output's peak level allows: a sine A sin(wn) has a second difference of at most A w^2. Clicks show up far
// above 1. On several channels, the worst of them, each against its own peak.
inline double discontinuity (const Channels& output, double toneFrequency, double sampleRate, std::size_t from = 0)
{
    double worst = 0.0;
    for (const auto& channel : output)
    {
        double peak = 0.0, sharpest = 0.0;
        for (auto i = std::max (from, std::size_t { 2 }); i < channel.size(); ++i)
        {
            peak = std::max (peak, static_cast<double> (std::abs (channel[i])));
            sharpest = std::max (sharpest, std::abs (static_cast<double> (channel[i]) - 2.0 * channel[i - 1] + channel[i - 2]));
        }
        const double w = 2.0 * std::numbers::pi * toneFrequency / sampleRate;
        worst = std::max (worst, sharpest / (peak * w * w));
    }
    return worst;
}

// A discontinuity() at or over this is a click.
inline constexpr double clickLimit = 2.0;

// --- How far two outputs differ -----------------------------------------------------------------------------------

// The worst relative error of output against expected times gain, over every sample: 0 when they match exactly.
// A sample whose expected value is 0 counts any output as the whole error.
inline double worstRelativeError (const Channels& output, const Channels& expected, double gain = 1.0)
{
    double worst = 0.0;
    for (std::size_t ch = 0; ch < expected.size(); ++ch)
        for (std::size_t i = 0; i < expected[ch].size(); ++i)
        {
            const double want = gain * expected[ch][i], got = output[ch][i];
            if (want == got)
                continue;
            worst = std::max (worst, want == 0.0 ? 1.0 : std::abs (got - want) / std::abs (want));
        }
    return worst;
}

} // namespace plugkit::test
