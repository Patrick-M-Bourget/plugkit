#pragma once

// Copied from eq1's engine/src/OutputLevelTap.h (eq1 at dbb1127), in namespace plugkit, with plugkit/OutputLevel.h
// included for OutputLevel and levelFloorDb in place of eq1/Engine.h, and <cstddef> for size_t; listed in eq1#231.

#include "OutputLevel.h"
#include "RunGrid.h"
#include "TruePeak.h"
#include "Units.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <vector>

namespace plugkit
{

// The Output Level of one channel: process() on the audio thread measures, read() on one reader
// thread takes the result. Neither allocates or locks, and read() touches only the two atomics, so
// prepare() may run while a reader reads.
//
// Peak is the largest absolute sample since the last read, or with True Peak on (setTruePeak), the larger of that and
// the 8x true-peak estimate between the samples (TruePeak.h, the estimator the Limiter and the loudness meter share),
// so a meter of a limiter holding a true-peak Ceiling shows what a delivery check measures. RMS is over a rectangular window of the
// last 300 ms, defined in samples, so it doesn't depend on how the audio is cut into blocks. The
// window is kept as per-run sums of squares (a run of the Engine's grid each, in double), rounded up to whole runs,
// and the reading moves on at each run's end.
class OutputLevelTap
{
public:
    static constexpr double windowSeconds = 0.3;

    // Allocates, unless the window is as long as before. Starts with a silent window and no peak.
    void prepare (double sampleRate)
    {
        windowSamples = static_cast<size_t> (std::max (1L, std::lround (windowSeconds * sampleRate)));
        runSums.assign ((windowSamples + runSamples - 1) / runSamples, 0.0);
        next = 0;
        windowSum = freshSum = runSum = 0.0;
        freshRuns = runCount = 0;
        silentSamples = windowSamples;
        truePeakMeter.prepare (1);
        peak.store (0.0f, std::memory_order_relaxed);
        meanSquare.store (0.0, std::memory_order_relaxed);
    }

    // True Peak on or off, from the next sample. Audio thread; allocates nothing. Off by default.
    void setTruePeak (bool on)
    {
        if (on != truePeak)
            truePeakMeter.reset();
        truePeak = on;
    }

    void process (const float* samples, int count)
    {
        float blockPeak = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            // A non-finite sample is silence, so neither the peak nor the running sum ever holds it.
            const float sample = std::isfinite (samples[i]) ? samples[i] : 0.0f;
            blockPeak = std::max (blockPeak, std::abs (sample));
            if (truePeak)
            {
                const float* channel = &sample;
                truePeakMeter.process (&channel, 1, 1);
            }
            const double square = static_cast<double> (sample) * sample;
            runSum += square;
            silentSamples = square == 0.0 ? silentSamples + 1 : 0;
            if (++runCount == runSamples)
                endRun();
        }

        if (truePeak)
            blockPeak = std::max (blockPeak, static_cast<float> (truePeakMeter.take()));
        // The peak may only grow until the reader takes it.
        float held = peak.load (std::memory_order_relaxed);
        while (blockPeak > held && ! peak.compare_exchange_weak (held, blockPeak, std::memory_order_relaxed))
        {
        }
        // A window of silence is exactly silent, whatever the running sum's rounding left.
        const bool silent = silentSamples >= windowSamples;
        const auto samplesInWindow = static_cast<double> (runSums.size()) * runSamples;
        meanSquare.store (silent ? 0.0 : std::max (windowSum, 0.0) / samplesInWindow, std::memory_order_relaxed);
    }

    OutputLevel read()
    {
        return { .peakDb = toDb (peak.exchange (0.0f, std::memory_order_relaxed)),
                 .rmsDb = toDb (std::sqrt (meanSquare.load (std::memory_order_relaxed))) };
    }

private:
    // The run's sum takes the oldest's place in the window.
    void endRun()
    {
        windowSum += runSum - runSums[next];
        runSums[next] = runSum;
        if (++next == runSums.size())
            next = 0;
        // A second sum starts afresh each window and replaces the running one once it has covered a
        // whole window, so rounding in the running sum doesn't build up past one window, with no
        // resum of the window on the audio thread.
        freshSum += runSum;
        if (++freshRuns == runSums.size())
        {
            windowSum = freshSum;
            freshSum = 0.0;
            freshRuns = 0;
        }
        runSum = 0.0;
        runCount = 0;
    }

    // In dB of amplitude, at least the floor; the floor too for NaN.
    static double toDb (double amplitude)
    {
        const double db = gainToDecibels (amplitude);
        return db > levelFloorDb ? db : levelFloorDb;
    }

    size_t windowSamples = 1;
    std::vector<double> runSums; // the window's per-run sums of squares, a ring
    size_t next = 0;             // where the next run's sum goes
    double windowSum = 0.0;      // of runSums
    double freshSum = 0.0;       // of the runs since it last replaced windowSum
    size_t freshRuns = 0;
    double runSum = 0.0;      // of the run in progress
    int runCount = 0;         // samples in the run in progress
    size_t silentSamples = 0; // how many samples in a row have been exactly 0
    bool truePeak = false;
    truepeak::Meter truePeakMeter; // one channel's, while True Peak is on

    std::atomic<float> peak { 0.0f };
    std::atomic<double> meanSquare { 0.0 };
    static_assert (std::atomic<float>::is_always_lock_free && std::atomic<double>::is_always_lock_free, "reading never locks");
};

} // namespace plugkit
