#pragma once

// Loudness after ITU-R BS.1770-4 and EBU R128,
// measured on the audio thread.
//
// - K-weighting: BS.1770's two stages, a high shelf (+4 dB above about 1.7 kHz) and a high-pass (the RLB curve, about
//   38 Hz), designed at any sample rate from their analogue prototypes, so 48 kHz gives the coefficients BS.1770
//   prints.
// - Momentary loudness: the mean square of the K-weighted channels over the last 400 ms; Short-term: over the last 3 s.
//   Both read again every 100 ms (EBU Tech 3341's minimum rate is 10 Hz).
// - Integrated loudness: the 400 ms blocks, overlapping by 75%, gated at -70 LUFS and then 10 LU under the gated mean
//   (BS.1770's two gates), since the meter last started.
// - Loudness Range (LRA): the short-term readings, every 100 ms, gated at -70 LUFS and then 20 LU under their mean, from
//   the 10th to the 95th percentile (EBU Tech 3342).
// - True peak: plugkit's shared true-peak estimator (TruePeak.h), the loudest since the meter last started.
//
// Each channel weighs 1: mono and stereo, as BS.1770 weighs left, right and centre. Gating keeps each block's mean
// square in a histogram of 0.01 LU bins with each bin's mean squares summed exactly, so the readings never depend on
// how long the meter has run and nothing allocates after prepare(). A block within a bin's width of a gate counts with
// its bin, which moves a reading by far less than EBU's 0.1 LU tolerance.

#include "plugkit/Biquad.h"
#include "plugkit/LatestValue.h"
#include "plugkit/TruePeak.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

namespace plugkit::loudness
{

// BS.1770's offset: loudness is -0.691 + 10 log10 of the weighted mean square, so a 1 kHz sine at -23 dBFS on both
// stereo channels reads -23 LUFS.
inline constexpr double offsetDb = -0.691;
// BS.1770's absolute gate and the relative gates: Integrated loudness's and EBU Tech 3342's Loudness Range's.
inline constexpr double absoluteGateLufs = -70.0;
inline constexpr double integratedRelativeGateLu = -10.0;
inline constexpr double rangeRelativeGateLu = -20.0;
// EBU Tech 3342's percentiles.
inline constexpr double rangeLowPercentile = 0.10;
inline constexpr double rangeHighPercentile = 0.95;
// The windows, in 100 ms steps.
inline constexpr int stepsPerMomentary = 4;
inline constexpr int stepsPerShortTerm = 30;
inline constexpr double stepSeconds = 0.1;

// What a silent window reads: no loudness at all.
inline constexpr double silence = -std::numeric_limits<double>::infinity();

// Loudness in LUFS of a weighted mean square, or silence for none.
inline double lufsOf (double meanSquare) { return meanSquare > 0.0 ? offsetDb + 10.0 * std::log10 (meanSquare) : silence; }

// The two K-weighting stages at sampleRate (BS.1770-4, from the analogue prototypes behind its 48 kHz coefficients).
struct KWeighting
{
    BiquadCoefficients shelf, highPass;

    explicit KWeighting (double sampleRate)
    {
        {
            constexpr double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (std::numbers::pi * f0 / sampleRate);
            const double vh = std::pow (10.0, gainDb / 20.0);
            const double vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            shelf = { (vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2.0 * (k * k - 1.0) / a0,
                      (1.0 - k / q + k * k) / a0 };
        }
        {
            constexpr double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (std::numbers::pi * f0 / sampleRate);
            const double a0 = 1.0 + k / q + k * k;
            highPass = { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
        }
    }
};

// One channel of K-weighting.
struct KWeightingState
{
    double shelf1 = 0.0, shelf2 = 0.0, pass1 = 0.0, pass2 = 0.0;

    double process (const KWeighting& k, double x)
    {
        const auto& s = k.shelf;
        const auto& h = k.highPass;
        const double y = biquadStep (s.b0, s.b1, s.b2, s.a1, s.a2, x, shelf1, shelf2);
        return biquadStep (h.b0, h.b1, h.b2, h.a1, h.a2, y, pass1, pass2);
    }
};

// Blocks' mean squares by loudness, in 0.01 LU bins from the absolute gate to +30 LUFS: how many, and their mean
// squares summed. A block under the absolute gate is never kept: both gates start there. A block louder than +30
// LUFS is kept in the top bin, which counts over any gate above it.
class GatingHistogram
{
public:
    static constexpr double binLu = 0.01;
    static constexpr double topLufs = 30.0;
    static constexpr int bins = static_cast<int> ((topLufs - absoluteGateLufs) / binLu);

    // Allocates.
    void prepare()
    {
        counts.assign (static_cast<std::size_t> (bins), 0);
        sums.assign (static_cast<std::size_t> (bins), 0.0);
        reset();
    }

    void reset()
    {
        std::fill (counts.begin(), counts.end(), 0);
        std::fill (sums.begin(), sums.end(), 0.0);
        total = 0;
        totalSum = 0.0;
    }

    void add (double meanSquare)
    {
        const double lufs = lufsOf (meanSquare);
        if (! (lufs > absoluteGateLufs))
            return;
        const auto bin = static_cast<std::size_t> (std::min (bins - 1, static_cast<int> ((lufs - absoluteGateLufs) / binLu)));
        ++counts[bin];
        sums[bin] += meanSquare;
        ++total;
        totalSum += meanSquare;
    }

    std::int64_t count() const { return total; }

    // The first bin whose blocks are over lufs: the bin holding it counts with the blocks over it when its middle is.
    int firstBinOver (double lufs) const
    {
        const double at = (lufs - absoluteGateLufs) / binLu - 0.5;
        return std::clamp (static_cast<int> (std::floor (at)) + 1, 0, bins);
    }

    // The mean of the blocks' mean squares over the absolute gate, and then of those over the relative gate, in LUFS.
    double gatedLufs (double relativeGateLu) const
    {
        if (total == 0)
            return silence;
        const double gate = lufsOf (totalSum / static_cast<double> (total)) + relativeGateLu;
        std::int64_t n = 0;
        double sum = 0.0;
        for (int b = std::min (firstBinOver (gate), bins - 1); b < bins; ++b)
        {
            n += counts[static_cast<std::size_t> (b)];
            sum += sums[static_cast<std::size_t> (b)];
        }
        return n > 0 ? lufsOf (sum / static_cast<double> (n)) : silence;
    }

    // EBU Tech 3342's Loudness Range of the blocks kept: those over the relative gate, from the low to the high
    // percentile, each read at its bin's middle. 0 with none.
    double range (bool* ready = nullptr) const
    {
        if (ready != nullptr) *ready = false;
        if (total == 0)
            return 0.0;
        const double gate = lufsOf (totalSum / static_cast<double> (total)) + rangeRelativeGateLu;
        const int first = firstBinOver (gate);
        std::int64_t n = 0;
        for (int b = first; b < bins; ++b)
            n += counts[static_cast<std::size_t> (b)];
        if (n < 2)
            return 0.0;
        if (ready != nullptr) *ready = true;
        const auto percentile = [&] (double fraction) {
            // The nearest-rank sample, as EBU Tech 3342's reference code rounds: index round((n - 1) * fraction).
            const auto rank = static_cast<std::int64_t> (std::llround (static_cast<double> (n - 1) * fraction));
            std::int64_t seen = 0;
            for (int b = first; b < bins; ++b)
            {
                seen += counts[static_cast<std::size_t> (b)];
                if (seen > rank)
                    return absoluteGateLufs + (b + 0.5) * binLu;
            }
            return absoluteGateLufs + (bins - 0.5) * binLu;
        };
        return percentile (rangeHighPercentile) - percentile (rangeLowPercentile);
    }

private:
    std::vector<std::int64_t> counts;
    std::vector<double> sums;
    std::int64_t total = 0;
    double totalSum = 0.0;
};

// The last 30 s of measured audio, oldest step first. The meter owns the ring so
// slow readers and closed editors cannot drop steps. A snapshot travels with the
// reading through the tap's existing lock-free handoff.
class History
{
public:
    static constexpr int capacity = static_cast<int> (30.0 / stepSeconds);
    struct Point { double shortTerm, momentary; };

    int size() const { return count; }
    void clear() { next = count = 0; }

    Point operator[] (int index) const
    {
        return points[static_cast<std::size_t> ((next + capacity - count + index) % capacity)];
    }

    void push (double shortTerm, double momentary)
    {
        points[static_cast<std::size_t> (next)] = { shortTerm, momentary };
        next = (next + 1) % capacity;
        count = std::min (count + 1, capacity);
    }

private:
    std::array<Point, capacity> points {};
    int next = 0, count = 0;
};

// What the meter reads, each in LUFS (or LU for the range, dB true peak linear for the peak); silence where a window
// heard nothing.
struct Reading
{
    double momentary = silence;
    double shortTerm = silence;
    double integrated = silence;
    double range = 0.0;
    double truePeak = 0.0;  // linear, the loudest since the meter started
    double seconds = 0.0;   // how long the meter has measured since it started
    bool rangeReady = false; // two or more short-term windows survived both gates

    History history;

    void clearProgramme()
    {
        history.clear();
        integrated = silence;
        range = truePeak = seconds = 0.0;
        rangeReady = false;
    }
};

// The loudness meter, on the audio thread: process() measures, reading() reads. Allocates in prepare() only.
class Meter
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        rate = sampleRate;
        weighting = KWeighting (sampleRate);
        channels = std::max (numChannels, 0);
        states.assign (static_cast<std::size_t> (channels), {});
        stepSamples = std::max (1, static_cast<int> (std::lround (stepSeconds * sampleRate)));
        steps.assign (static_cast<std::size_t> (stepsPerShortTerm), 0.0);
        integrated.prepare();
        shortTerms.prepare();
        peaks.prepare (channels);
        restart();
    }

    // Starts the meter again: its windows, its Integrated loudness, Loudness Range and true peak.
    void restart()
    {
        for (auto& s : states)
            s = {};
        std::fill (steps.begin(), steps.end(), 0.0);
        stepPosition = 0;
        stepsMeasured = 0;
        stepSum = 0.0;
        stepCount = 0;
        integrated.reset();
        shortTerms.reset();
        peaks.reset();
        latest = {};
        measured = 0;
    }

    // Starts Integrated loudness, Loudness Range and the true peak again, keeping the momentary and short-term windows
    // on screen. Only blocks wholly after this count towards Integrated loudness and Loudness Range.
    void resetIntegrated()
    {
        // Previous completed steps keep the two rolling displays alive. Discard
        // unfinished energy and filter tails so no earlier audio enters the new pass.
        for (auto& state : states) state = {};
        stepCount = 0;
        stepSum = 0.0;
        stepsMeasured = 0;
        integrated.reset();
        shortTerms.reset();
        peaks.reset();
        measured = 0;
        latest.clearProgramme();
    }

    // Measures numSamples of numChannels channels (at most those prepared). Returns whether a 100 ms step ended, so
    // the readings moved on.
    bool process (const float* const* audio, int numChannels, int numSamples)
    {
        const int count = std::min (numChannels, channels);
        peaks.process (audio, count, numSamples);
        // Include the last sample even if the host stops before the interpolation delay elapses.
        double peak = latest.truePeak;
        bool stepped = false;
        for (int i = 0; i < numSamples; ++i)
        {
            double square = 0.0;
            for (int ch = 0; ch < count; ++ch)
            {
                const double x = static_cast<double> (audio[ch][i]);
                peak = std::max (peak, std::abs (x));
                const double y = states[static_cast<std::size_t> (ch)].process (weighting, x);
                square += y * y;
            }
            stepSum += square;
            if (++stepCount == stepSamples)
            {
                endStep();
                stepped = true;
            }
        }
        latest.truePeak = std::max (peak, peaks.peak());
        return stepped;
    }

    const Reading& reading() const { return latest; }

    // How many samples a 100 ms step is at the prepared rate.
    int samplesPerStep() const { return stepSamples; }

private:
    void endStep()
    {
        steps[static_cast<std::size_t> (stepPosition)] = stepSum;
        stepPosition = (stepPosition + 1) % stepsPerShortTerm;
        stepSum = 0.0;
        stepCount = 0;
        ++stepsMeasured;
        measured += stepSamples;

        const double momentary = windowMeanSquare (stepsPerMomentary);
        const double shortTerm = windowMeanSquare (stepsPerShortTerm);
        if (stepsMeasured >= stepsPerMomentary)
            integrated.add (momentary);
        if (stepsMeasured >= stepsPerShortTerm)
            shortTerms.add (shortTerm);
        latest.momentary = lufsOf (momentary);
        latest.shortTerm = lufsOf (shortTerm);
        latest.integrated = integrated.gatedLufs (integratedRelativeGateLu);
        // Keep the rolling meter live through Restart, but only draw complete
        // windows from the new pass. A missing point still occupies 100 ms.
        latest.history.push (stepsMeasured >= stepsPerShortTerm ? latest.shortTerm : silence,
                             stepsMeasured >= stepsPerMomentary ? latest.momentary : silence);
        latest.range = shortTerms.range (&latest.rangeReady);
        latest.seconds = static_cast<double> (measured) / rate;
    }

    // The mean square over the last count steps.
    double windowMeanSquare (int count) const
    {
        double sum = 0.0;
        for (int k = 1; k <= count; ++k)
            sum += steps[static_cast<std::size_t> ((stepPosition - k + stepsPerShortTerm) % stepsPerShortTerm)];
        return sum / (static_cast<double> (count) * stepSamples);
    }

    double rate = 48000.0;
    KWeighting weighting { 48000.0 };
    int channels = 0;
    std::vector<KWeightingState> states;
    int stepSamples = 4800;
    std::vector<double> steps; // the last 30 steps' K-weighted squares, summed over the channels
    int stepPosition = 0;
    std::int64_t stepsMeasured = 0; // steps since Integrated loudness last started
    double stepSum = 0.0;
    int stepCount = 0;
    GatingHistogram integrated, shortTerms;
    truepeak::Meter peaks;
    Reading latest;
    std::int64_t measured = 0;
};

// The meter between the audio thread and one reader: the audio thread measures and publishes each step's reading, the
// reader takes the newest and may ask for Integrated loudness to start again. Neither side blocks or allocates after
// prepare(), which runs while nothing reads.
class Tap
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        meter.prepare (sampleRate, numChannels);
        resetAsked.store (false, std::memory_order_relaxed);
        latest.publish (meter.reading());
    }

    // On the audio thread.
    void process (const float* const* audio, int numChannels, int numSamples)
    {
        if (resetAsked.exchange (false, std::memory_order_acq_rel))
        {
            meter.resetIntegrated();
            latest.publish (meter.reading());
        }
        // Paused, it measures nothing: every reading, Integrated's too, holds where it stood until it goes on.
        if (pausedAsked.load (std::memory_order_acquire))
            return;
        // Do not lose a final transient when playback pauses between loudness steps.
        const double previousPeak = meter.reading().truePeak;
        if (meter.process (audio, numChannels, numSamples) || meter.reading().truePeak > previousPeak)
            latest.publish (meter.reading());
    }

    // On the reader's thread: the newest reading published, or null if none since the last.
    const Reading* takeLatest() { return latest.takeLatest(); }

    // On any thread: Integrated loudness, Loudness Range and the true peak start again at the audio thread's next
    // block.
    void askReset() { resetAsked.store (true, std::memory_order_release); }
    // On any thread: pauses the measuring from the audio thread's next block, or goes on with it (Pro-L 2's pause),
    // every reading held as it stood meanwhile. A reset while paused still starts Integrated again.
    void setPaused (bool paused) { pausedAsked.store (paused, std::memory_order_release); }
    bool isPaused() const { return pausedAsked.load (std::memory_order_acquire); }

    // On the audio thread: the meter itself.
    const Meter& audioMeter() const { return meter; }

private:
    Meter meter;
    LatestValue<Reading> latest;
    std::atomic<bool> resetAsked { false }, pausedAsked { false };
};

} // namespace plugkit::loudness
