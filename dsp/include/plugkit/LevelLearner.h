#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace plugkit
{

// One-shot reference level for dynamics setup. Feed the peak detector reading for each short run
// with its duration in audio samples. Quiet gaps pause learning, so a count-in or rests do not
// lower the reference. Use one thread for both reads and writes. No heap storage or audio buffering.
class LevelLearner
{
public:
    void reset (double sampleRate) noexcept
    {
        windowSamples = std::isfinite (sampleRate) && sampleRate > 0.0
                          ? std::max (1.0, std::round (sampleRate / 20.0)) : 0.0;
        filled = 0;
        withinWindow = 0;
        peak = floorDb;
    }

    void push (double detectorDb, int samples) noexcept
    {
        if (windowSamples == 0 || ! std::isfinite (detectorDb) || detectorDb <= floorDb)
            return;

        double remaining = samples;
        while (remaining > 0 && ! ready())
        {
            const double take = std::min (remaining, windowSamples - withinWindow);
            peak = std::max (peak, detectorDb);
            withinWindow += take;
            remaining -= take;
            if (withinWindow == windowSamples)
            {
                // Keep the 50 ms peaks sorted. Each insertion takes at most 59 comparisons.
                auto i = filled++;
                while (i > 0 && peaks[i - 1] > peak)
                {
                    peaks[i] = peaks[i - 1];
                    --i;
                }
                peaks[i] = peak;
                withinWindow = 0;
                peak = floorDb;
            }
        }
    }

    // After three seconds of active material the reading remains fixed until reset.
    bool ready() const noexcept { return filled == peaks.size(); }
    double progress() const noexcept
    {
        return windowSamples > 0 ? (static_cast<double> (filled) + withinWindow / windowSamples)
                                       / static_cast<double> (peaks.size()) : 0.0;
    }

    // Nearest-rank 90th percentile of the window peaks. Ignore isolated spikes, but include
    // recurring accents. Only use this result when ready(). Before then it returns the gate floor.
    double levelDb() const noexcept { return ready() ? peaks[peaks.size() * 9 / 10 - 1] : floorDb; }

private:
    static constexpr double floorDb = -80.0;
    std::array<double, 60> peaks {};
    std::size_t filled = 0;
    double windowSamples = 0, withinWindow = 0, peak = floorDb;
};

} // namespace plugkit
