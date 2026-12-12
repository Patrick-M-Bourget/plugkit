#pragma once

// New in plugkit: what a test of a delay or reverb reads off a tail. How fast it decays (the energy decay curve, by
// Schroeder's backward integration, and RT60 from it), how dense its echoes are (the normalised echo density), whether
// it is silent after its tail, and a scene for a CPU budget that has a tail in it. Each reads audio already rendered,
// so it allocates only outside the block it measures. Plain C++, no JUCE.

#include "Signals.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace plugkit::test
{

// --- How fast a tail decays ---------------------------------------------------------------------------------------

// The energy decay curve of an impulse response, in dB: at each sample, the energy from there to the end against the
// whole response's (Schroeder's backward integration), so it starts at 0 dB and only falls. A response with no
// energy reads -infinity throughout.
inline std::vector<double> energyDecayDb (const std::vector<float>& response)
{
    std::vector<double> curve (response.size());
    double remaining = 0.0;
    for (std::size_t i = response.size(); i-- > 0;)
    {
        remaining += static_cast<double> (response[i]) * static_cast<double> (response[i]);
        curve[i] = remaining;
    }
    const double total = remaining;
    for (auto& value : curve)
        value = total > 0.0 && value > 0.0 ? 10.0 * std::log10 (value / total) : -std::numeric_limits<double>::infinity();
    return curve;
}

// The time (seconds) a response takes to decay by 60 dB, from the straight line fitted (least squares) to its energy
// decay curve between fromDb and toDb: by default -5 and -35 dB, the T30 of ISO 3382. Where the response ends, the
// backward integration plunges (nothing is left to integrate), so the response must run on past toDb: NaN unless the
// curve reaches 10 dB under toDb.
inline double rt60 (const std::vector<float>& response, double sampleRate, double fromDb = -5.0, double toDb = -35.0)
{
    const auto curve = energyDecayDb (response);
    double n = 0.0, sumT = 0.0, sumL = 0.0, sumTT = 0.0, sumTL = 0.0;
    bool reached = false;
    for (std::size_t i = 0; i < curve.size(); ++i)
    {
        if (curve[i] > fromDb)
            continue;
        if (curve[i] < toDb)
        {
            reached = true;
            break;
        }
        const double t = static_cast<double> (i) / sampleRate;
        n += 1.0;
        sumT += t;
        sumL += curve[i];
        sumTT += t * t;
        sumTL += t * curve[i];
    }
    const bool ranOn = ! curve.empty() && curve.back() <= toDb - 10.0;
    if (! reached || ! ranOn || n < 2.0)
        return std::numeric_limits<double>::quiet_NaN();
    const double slope = (n * sumTL - sumT * sumL) / (n * sumTT - sumT * sumT); // dB per second
    return slope < 0.0 ? -60.0 / slope : std::numeric_limits<double>::quiet_NaN();
}

// --- How dense its echoes are -------------------------------------------------------------------------------------

// The normalised echo density (Abel and Huang, 2006) of a response, one value for each whole window of windowSeconds
// (window i covers samples i W to (i + 1) W - 1): the fraction of the window's samples further from zero than its RMS,
// over erfc (1 / sqrt 2), the fraction Gaussian noise has. Gaussian noise reads about 1; k equal impulses in a window
// of W samples, and silence otherwise, read (k / W) / erfc (1 / sqrt 2). A rectangular window, so each window's
// reading depends on its samples alone. A silent window reads 0.
inline std::vector<double> echoDensity (const std::vector<float>& response, double sampleRate, double windowSeconds = 0.02)
{
    const auto window = static_cast<std::size_t> (std::max (1L, std::lround (windowSeconds * sampleRate)));
    const double gaussianFraction = std::erfc (1.0 / std::sqrt (2.0));
    std::vector<double> density;
    for (std::size_t start = 0; start + window <= response.size(); start += window)
    {
        double power = 0.0;
        for (std::size_t i = start; i < start + window; ++i)
            power += static_cast<double> (response[i]) * static_cast<double> (response[i]);
        const double rms = std::sqrt (power / static_cast<double> (window));
        std::size_t outside = 0;
        if (rms > 0.0)
            for (std::size_t i = start; i < start + window; ++i)
                outside += std::abs (static_cast<double> (response[i])) > rms ? 1u : 0u;
        density.push_back (static_cast<double> (outside) / static_cast<double> (window) / gaussianFraction);
    }
    return density;
}

// --- Silence after the tail ---------------------------------------------------------------------------------------

// The first sample from which samples stay under floorDb (dBFS, linear |x| under its gain) to the end: 0 if all of
// them do, samples.size() if the last one doesn't.
inline std::size_t silentFrom (const std::vector<float>& samples, double floorDb = -120.0)
{
    const double floor = gainOf (floorDb);
    for (std::size_t i = samples.size(); i-- > 0;)
        if (std::abs (static_cast<double> (samples[i])) >= floor)
            return i + 1;
    return 0;
}

// The first sample from which every channel stays under floorDb.
inline std::size_t silentFrom (const Channels& audio, double floorDb = -120.0)
{
    std::size_t from = 0;
    for (const auto& channel : audio)
        from = std::max (from, silentFrom (channel, floorDb));
    return from;
}

// Whether every channel is under floorDb from sample on: the tail has ended by then, and nothing else comes after it.
inline bool silentAfter (const Channels& audio, std::size_t sample, double floorDb = -120.0)
{
    return silentFrom (audio, floorDb) <= sample;
}

// --- A scene with a tail, for a CPU budget ------------------------------------------------------------------------

// A CPU scene for an effect with a long tail: burstSeconds of seeded full-scale noise (noise() doubled, -1 to 1) on
// each channel, then tailSeconds of exact silence, so a budget measures the tail ringing out (a reverb's diffusers, a
// feedback delay's echoes) and not only the input. The silence is digital zero: whatever the effect puts out there is
// its own, subnormals included unless it flushes them.
inline Channels tailScene (int numChannels, double sampleRate, double burstSeconds = 0.5, double tailSeconds = 10.0,
                           std::uint32_t seed = 1)
{
    const auto burst = static_cast<int> (std::lround (burstSeconds * sampleRate));
    const auto total = burst + static_cast<int> (std::lround (tailSeconds * sampleRate));
    auto audio = noise (numChannels, total, seed);
    for (auto& channel : audio)
        for (std::size_t i = 0; i < channel.size(); ++i)
            channel[i] = i < static_cast<std::size_t> (burst) ? 2.0f * channel[i] : 0.0f;
    return audio;
}

} // namespace plugkit::test
