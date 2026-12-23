#pragma once

// New in plugkit, for the drum-bleed validation harness: the metrics the scorer applies to dry and
// processed renders, and the gates the deliberate-failure controls must fail. Spill reduction and target loss are the
// dB ratios of RMS between a baseline and a processed region, computed between hits and during the target
// independently. Attack peak change is the signed peak change over the first 12 ms of the target region. Reconstruction
// checks dry = wet + removed after flushing and trimming to the declared latency. Offset and startup checks catch a
// render whose samples don't align with the dry. Plain C++, no JUCE.

#include "plugkit/test/Bleed.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace plugkit::test::bleed
{

// --- Regions and levels ───────────────────────────────────────────────────────────────────────────────────────

// A region of samples in [fromSample, toSample).
struct Region
{
    int fromSample = 0;
    int toSample = 0;
    int numSamples() const { return std::max (0, toSample - fromSample); }
};

// Is [from, from + count) a valid region of `samples`? Every metric in this header rejects (rather than reads)
// out-of-bounds regions: an invalid region reads NaN for dB metrics and 1.0 for ratios, which callers must not
// treat as a measured value.
inline bool regionInBounds (const std::vector<float>& samples, int from, int count)
{
    return count > 0 && from >= 0 && from + count <= static_cast<int> (samples.size());
}

// The RMS of the region in dB. -infinity when the region is empty (never silent-and-quiet, which would read as a
// huge gain), NaN when the region is out of bounds.
inline double regionRmsDb (const std::vector<float>& samples, int from, int count)
{
    if (count <= 0)
        return -std::numeric_limits<double>::infinity();
    if (! regionInBounds (samples, from, count))
        return std::numeric_limits<double>::quiet_NaN();
    return rmsDbAt (samples, from, count);
}

// The loudest sample of the region. NaN when the region is out of bounds.
inline double regionPeak (const std::vector<float>& samples, int from, int count)
{
    if (! regionInBounds (samples, from, count))
        return std::numeric_limits<double>::quiet_NaN();
    double peak = 0.0;
    for (int i = 0; i < count; ++i)
        peak = std::max (peak, std::abs (static_cast<double> (samples[static_cast<std::size_t> (from + i)])));
    return peak;
}

// --- Spill reduction and target loss ──────────────────────────────────────────────────────────────────────────

// Spill reduction: 20 log10(RMS(baseline) / RMS(processed)) over the region. Positive means less spill. A region
// whose baseline is -infinity reads -infinity (no baseline to reduce: a -infinity ratio would be a lie). A processed
// region of -infinity reads +infinity: the spill is gone.
inline double spillReductionDb (const std::vector<float>& baseline, const std::vector<float>& processed, int from = 0, int count = -1)
{
    const int n = count < 0 ? static_cast<int> (baseline.size()) - from : count;
    if (n <= 0)
        return -std::numeric_limits<double>::infinity();
    if (! regionInBounds (baseline, from, n) || ! regionInBounds (processed, from, n))
        return std::numeric_limits<double>::quiet_NaN();
    const double base = rmsDbAt (baseline, from, n);
    const double proc = rmsDbAt (processed, from, n);
    if (! std::isfinite (base))
        return -std::numeric_limits<double>::infinity();
    return base - proc; // positive means the processed region is quieter: spill reduced
}

// Target loss: the same ratio applied to the target region. Positive means the target is attenuated; negative or
// zero means it is preserved or boosted. The same convention (baseline minus processed, in dB).
inline double targetLossDb (const std::vector<float>& baseline, const std::vector<float>& processed, int from = 0, int count = -1)
{
    return spillReductionDb (baseline, processed, from, count);
}

// Signed attack peak change over the first `attackMs` milliseconds of the region: 20 log10(peak(wet) / peak(dry)),
// in dB. Negative means the attack is attenuated; positive means boosted. -infinity when the processed peak is 0.
inline double attackPeakChangeDb (const std::vector<float>& dry, const std::vector<float>& wet, double sampleRate, int from = 0, double attackMs = 12.0)
{
    const int count = std::max (1, static_cast<int> (attackMs * sampleRate / 1000.0));
    const double dryPeak = regionPeak (dry, from, count);
    const double wetPeak = regionPeak (wet, from, count);
    if (std::isnan (dryPeak) || std::isnan (wetPeak))
        return std::numeric_limits<double>::quiet_NaN();
    if (wetPeak == 0.0)
        return -std::numeric_limits<double>::infinity();
    if (dryPeak == 0.0)
        return std::numeric_limits<double>::infinity();
    return 20.0 * std::log10 (wetPeak / dryPeak);
}

// Relative waveform error: the RMS of the difference over the region, over the RMS of the dry. 0 when identical.
inline double waveformErrorRatio (const std::vector<float>& dry, const std::vector<float>& wet, int from = 0, int count = -1)
{
    const int n = count < 0 ? static_cast<int> (dry.size()) - from : count;
    if (n <= 0)
        return 1.0;
    if (! regionInBounds (dry, from, n) || ! regionInBounds (wet, from, n))
        return std::numeric_limits<double>::quiet_NaN();
    double errorPower = 0.0, dryPower = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double difference = static_cast<double> (dry[static_cast<std::size_t> (from + i)]) - static_cast<double> (wet[static_cast<std::size_t> (from + i)]);
        const double drySample = static_cast<double> (dry[static_cast<std::size_t> (from + i)]);
        errorPower += difference * difference;
        dryPower += drySample * drySample;
    }
    if (dryPower == 0.0)
        return errorPower == 0.0 ? 0.0 : 1.0;
    return std::sqrt (errorPower / dryPower);
}

// --- Reconstruction ───────────────────────────────────────────────────────────────────────────────────────────

// The worst absolute error of dry − (wet + removed) over the region. 0 when dry is reconstructed exactly.
inline double reconstructionError (const std::vector<float>& dry, const std::vector<float>& wet, const std::vector<float>& removed, int from = 0, int count = -1)
{
    const int n = count < 0 ? static_cast<int> (dry.size()) - from : count;
    if (n <= 0)
        return 0.0;
    if (! regionInBounds (dry, from, n) || ! regionInBounds (wet, from, n) || ! regionInBounds (removed, from, n))
        return std::numeric_limits<double>::quiet_NaN();
    double worst = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double reconstructed = static_cast<double> (wet[static_cast<std::size_t> (from + i)]) + static_cast<double> (removed[static_cast<std::size_t> (from + i)]);
        worst = std::max (worst, std::abs (static_cast<double> (dry[static_cast<std::size_t> (from + i)]) - reconstructed));
    }
    return worst;
}

// --- Latency alignment ─────────────────────────────────────────────────────────────────────────────────────────

// Align dry, wet and removed after the stage's declared latency has been flushed: the wet and removed are trimmed
// by `latencySamples` samples from the start (the silence the stage pre-fills for its own latency) so that they read
// the same timeline as the dry, from the fixture's first sample on. The dry keeps its own length; the wet and
// removed keep as many samples as the flushed output holds. Empty containers (or an empty first channel) are
// rejected before any access. An incomplete render — a wet or removed shorter than the declared latency, fewer samples
// than the fixture, or a dry shorter than the fixture — returns nullopt rather than a silently shortened
// alignment, and the caller must reject it. The `trimmedSamples` field reports the cut.
struct Aligned
{
    std::vector<float> dry;
    std::vector<float> wet;
    std::vector<float> removed;
    int trimmedSamples = 0;
};

inline std::optional<Aligned> alignAfterFlush (const Channels& dry, const Channels& wet, const Channels& removed, int latencySamples, int fixtureLength)
{
    if (latencySamples < 0 || fixtureLength <= 0)
        return std::nullopt;
    // Empty channels are a caller error, not an alignment: reject before any .front() access.
    if (dry.empty() || wet.empty() || removed.empty() || dry.front().empty() || wet.front().empty() || removed.front().empty())
        return std::nullopt;
    const auto& dryChannel = dry.front();
    const auto& wetChannel = wet.front();
    const auto& removedChannel = removed.front();
    if (static_cast<int> (dryChannel.size()) < fixtureLength)
        return std::nullopt;
    const int availableWet = static_cast<int> (wetChannel.size()) - latencySamples;
    const int availableRemoved = static_cast<int> (removedChannel.size()) - latencySamples;
    if (availableWet < fixtureLength || availableRemoved < fixtureLength)
        return std::nullopt;

    Aligned out;
    out.trimmedSamples = latencySamples;
    out.dry.assign (dryChannel.begin(), dryChannel.begin() + fixtureLength);
    out.wet.assign (wetChannel.begin() + latencySamples, wetChannel.begin() + latencySamples + fixtureLength);
    out.removed.assign (removedChannel.begin() + latencySamples, removedChannel.begin() + latencySamples + fixtureLength);
    return out;
}

// --- Startup and final samples ────────────────────────────────────────────────────────────────────────────────

// The worst absolute error of dry vs wet over `count` samples starting at `from` (default 0: the first samples of
// the fixture, the startup region). The region is the caller's call: the startup and final gates are about the
// part of the fixture the harness protects (for a bleed render, the target), not about the spill region, where the
// render is designed to differ.
inline double startupError (const std::vector<float>& dry, const std::vector<float>& wet, int count, int from = 0)
{
    if (! regionInBounds (dry, from, count) || ! regionInBounds (wet, from, count))
        return std::numeric_limits<double>::quiet_NaN();
    double worst = 0.0;
    for (int i = from; i < from + count; ++i)
        worst = std::max (worst, std::abs (static_cast<double> (dry[static_cast<std::size_t> (i)]) - static_cast<double> (wet[static_cast<std::size_t> (i)])));
    return worst;
}

// The worst absolute error of dry vs wet over `count` samples ending at `toSample` (default the end of the fixture,
// the final region).
inline double finalError (const std::vector<float>& dry, const std::vector<float>& wet, int count, int toSample = -1)
{
    const int end = toSample < 0 ? static_cast<int> (dry.size()) : toSample;
    const int from = std::max (0, end - count);
    if (end <= from || end > static_cast<int> (dry.size()) || end > static_cast<int> (wet.size()))
        return std::numeric_limits<double>::quiet_NaN();
    double worst = 0.0;
    for (int i = from; i < end; ++i)
        worst = std::max (worst, std::abs (static_cast<double> (dry[static_cast<std::size_t> (i)]) - static_cast<double> (wet[static_cast<std::size_t> (i)])));
    return worst;
}

// --- Sample lag ────────────────────────────────────────────────────────────────────────────────────────────────

// The number of samples wet is delayed relative to dry (positive means wet comes later), found by cross-correlation
// over a bounded search window. 0 when the correlation is weak (e.g. wet is silence): an honest 0 rather than a
// confident guess.
inline int sampleLag (const std::vector<float>& dry, const std::vector<float>& wet, int search = 256)
{
    const int n = std::min<int> (static_cast<int> (dry.size()), static_cast<int> (wet.size()));
    if (n <= 0)
        return 0;
    double best = 0.0;
    int bestLag = 0;
    for (int lag = -search; lag <= search; ++lag)
    {
        double sum = 0.0, dryPower = 0.0, wetPower = 0.0;
        for (int j = 0; j < n; ++j)
        {
            const int i = j - lag;
            if (i < 0 || i >= n)
                continue;
            const double d = static_cast<double> (dry[static_cast<std::size_t> (j)]);
            const double w = static_cast<double> (wet[static_cast<std::size_t> (i)]);
            sum += d * w;
            dryPower += d * d;
            wetPower += w * w;
        }
        if (dryPower == 0.0 || wetPower == 0.0)
            continue;
        const double correlation = sum / std::sqrt (dryPower * wetPower);
        if (correlation > best)
        {
            best = correlation;
            bestLag = lag;
        }
    }
    return bestLag;
}

// --- The harness gates ────────────────────────────────────────────────────────────────────────────────────────

// Gates the deliberate-failure controls must fail. Each gate is applied to a metric; a good render passes
// all of them, a bad control fails the one its name names. These are the harness's own thresholds, not
// production acceptance thresholds for the bleed chain.
inline constexpr double harnessMaxLagSamples = 0;                 // the aligned render must not shift in either direction: |lag| <= 0
inline constexpr double harnessMaxStartupError = 1.0e-3;          // the startup region must match the dry
inline constexpr double harnessMaxFinalError = 1.0e-3;            // the final region must match the dry
inline constexpr double harnessMinSpillReductionDb = 3.0;         // a pass-through control reads 0 dB and must fail
inline constexpr double harnessMaxTargetLossDb = 1.0;             // a mute control reads huge and must fail
inline constexpr double harnessMaxAttackPeakChangeDb = 2.0;       // the attack must not move more than this, in magnitude
inline constexpr double harnessMaxReconstructionError = 1.0e-5;   // dry = wet + removed, standard full scale

} // namespace plugkit::test::bleed
