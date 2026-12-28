// Copied from eq1's plugin/AnalyzerSpectrum.cpp (eq1 at dbb1127), in namespace plugkit::ui.

#include "AnalyzerSpectrum.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace plugkit::ui
{

namespace
{
// Time constants of the smoothing, in seconds.
double timeConstantOf (AnalyzerSpeed speed)
{
    switch (speed)
    {
        case AnalyzerSpeed::verySlow: return 2.0;
        case AnalyzerSpeed::slow: return 0.8;
        case AnalyzerSpeed::medium: return 0.3;
        case AnalyzerSpeed::fast: return 0.1;
        case AnalyzerSpeed::veryFast: return 0.03;
    }
    return 0.3;
}

constexpr double silence = 1.0e-20; // -200 dB

// How long a tap may send nothing before the spectrum falls away: longer than the largest host
// blocks take to arrive (8192 samples at 44.1 kHz is 186 ms), so those don't flicker it.
constexpr double hold = 0.25;

// How fast Peak Hold falls, whatever the speed.
constexpr double peakHoldFallDbPerSecond = 6.0;
} // namespace

int AnalyzerSpectrum::fftSize (double sampleRate, AnalyzerResolution resolution)
{
    const int scale = sampleRate <= 50000.0 ? 1 : sampleRate <= 100000.0 ? 2 : 4;
    return (1024 << static_cast<int> (resolution)) * scale;
}

void AnalyzerSpectrum::prepare (double newSampleRate, AnalyzerResolution newResolution)
{
    sampleRate = newSampleRate;
    resolution = newResolution;
    size = fftSize (sampleRate, resolution);
    fft = std::make_unique<juce::dsp::FFT> (static_cast<int> (std::log2 (size)));

    window.resize (static_cast<size_t> (size));
    double sum = 0.0;
    for (size_t i = 0; i < window.size(); ++i)
    {
        window[i] = static_cast<float> (0.5 - 0.5 * std::cos (2.0 * std::numbers::pi * static_cast<double> (i) / size));
        sum += window[i];
    }
    // A sine of amplitude A peaks at A x sum / 2 in its bin.
    windowGain = sum / 2.0;

    history.assign (static_cast<size_t> (size), 0.0f);
    historyWrite = 0;
    trailingZeros = history.size();
    transformDirty = false;
    secondsSilent = 0.0;
    transform.assign (static_cast<size_t> (2 * size), 0.0f);
    power.assign (static_cast<size_t> (size / 2 + 1), silence);
    held.assign (power.size(), silence);
}

void AnalyzerSpectrum::push (const float* samples, int count)
{
    if (count <= 0 || history.empty())
        return;

    // Only the last window can affect the next transform. Split at the ring
    // boundary so neither the copy nor the windowing needs a modulo per sample.
    samples += std::max (0, count - size);
    const auto n = static_cast<size_t> (std::min (count, size));
    const auto first = std::min (n, history.size() - historyWrite);
    std::copy_n (samples, first, history.data() + historyWrite);
    std::copy_n (samples + first, n - first, history.data());
    historyWrite = (historyWrite + n) % history.size();
    secondsSilent = 0.0;
    transformDirty = true;

    // A block of zeros is still audio. Only skip the FFT once the entire
    // history is zero, including any signal left from previous blocks.
    auto end = n;
    while (end > 0 && juce::exactlyEqual (samples[end - 1], 0.0f))
        --end;
    trailingZeros = end == 0 ? std::min (history.size(), trailingZeros + n) : n - end;
}

void AnalyzerSpectrum::update (double seconds, AnalyzerSpeed speed)
{
    if (fft == nullptr)
        return;
    // A tap that has sent nothing for a while (a disconnected Sidechain, a host that stopped
    // processing) shows silence, not its last samples over and over.
    const bool heard = secondsSilent <= hold && trailingZeros < history.size();
    secondsSilent += seconds;
    // During the hold, reuse the last transform but keep smoothing and Peak Hold moving.
    if (heard && transformDirty)
    {
        // The newest size samples, oldest first, windowed.
        const auto first = history.size() - historyWrite;
        for (size_t i = 0; i < first; ++i)
            transform[i] = history[historyWrite + i] * window[i];
        for (size_t i = 0; i < historyWrite; ++i)
            transform[first + i] = history[i] * window[first + i];
        std::fill (transform.begin() + size, transform.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (transform.data(), true);
        transformDirty = false;
    }

    const double amount = 1.0 - std::exp (-seconds / timeConstantOf (speed));
    const double fall = std::pow (10.0, -peakHoldFallDbPerSecond * seconds / 10.0);
    const auto smooth = [&] (size_t bin, double framePower) {
        power[bin] += (framePower - power[bin]) * amount;
        held[bin] = std::max ({ held[bin] * fall, framePower, silence });
    };
    if (! heard)
    {
        for (size_t bin = 0; bin < power.size(); ++bin)
            smooth (bin, silence);
        return;
    }
    for (size_t bin = 0; bin < power.size(); ++bin)
    {
        const double amplitude = transform[bin] / windowGain;
        smooth (bin, std::max (amplitude * amplitude, silence));
    }
}

double AnalyzerSpectrum::levelDbOf (const std::vector<double>& perBin, double frequency, double tiltDbPerOctave) const
{
    double shown = silence;
    if (! perBin.empty())
    {
        const double bin = std::clamp (binOf (frequency), 0.0, static_cast<double> (perBin.size() - 1));
        const auto below = static_cast<size_t> (bin);
        const auto above = std::min (below + 1, perBin.size() - 1);
        const double fraction = bin - static_cast<double> (below);
        shown = perBin[below] + (perBin[above] - perBin[below]) * fraction;
    }
    return 10.0 * std::log10 (shown) + tiltDbPerOctave * std::log2 (frequency / 1000.0);
}

double AnalyzerSpectrum::levelDb (double frequency, double tiltDbPerOctave) const
{
    return levelDbOf (power, frequency, tiltDbPerOctave);
}

bool AnalyzerSpectrum::hasLevelAbove (double floorDb) const
{
    const auto floorPower = std::pow (10.0, floorDb / 10.0);
    return std::any_of (power.begin(), power.end(), [floorPower] (double p) { return p > floorPower; });
}

double AnalyzerSpectrum::heldLevelDb (double frequency, double tiltDbPerOctave) const
{
    return levelDbOf (held, frequency, tiltDbPerOctave);
}

void AnalyzerSpectrum::clearPeakHold()
{
    std::fill (held.begin(), held.end(), silence);
}

void AnalyzerSpectrum::forgetShown()
{
    std::fill (power.begin(), power.end(), silence);
    clearPeakHold();
}

double AnalyzerSpectrum::peakNear (double frequency) const
{
    if (power.size() < 3)
        return frequency;
    const double sixth = std::exp2 (1.0 / 6.0);
    const auto first = static_cast<size_t> (std::clamp (std::floor (binOf (frequency / sixth)), 1.0, static_cast<double> (power.size() - 2)));
    const auto last = static_cast<size_t> (std::clamp (std::ceil (binOf (frequency * sixth)), static_cast<double> (first), static_cast<double> (power.size() - 2)));
    size_t top = first;
    for (size_t bin = first; bin <= last; ++bin)
        if (power[bin] > power[top])
            top = bin;
    // The highest point is only a peak if it is higher than both its neighbours.
    if (power[top] <= power[top - 1] || power[top] <= power[top + 1])
        return frequency;

    // A parabola through the top bin and its neighbours, in dB, places the peak between bins.
    const double left = 10.0 * std::log10 (power[top - 1]), centre = 10.0 * std::log10 (power[top]),
                 right = 10.0 * std::log10 (power[top + 1]);
    const double curvature = left - 2.0 * centre + right;
    const double offset = curvature < 0.0 ? 0.5 * (left - right) / curvature : 0.0;
    return (static_cast<double> (top) + std::clamp (offset, -0.5, 0.5)) * sampleRate / size;
}

} // namespace plugkit::ui
