#pragma once

// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 923bc0d): the readings of the input and the key
// its visualizer kept for its Trail view, as a class of its own any time-effect view draws from, with the input's level
// as its Field view sizes the input puck by, and the envelope its Trail view drew the input and the key's Duck band by.

#include "plugkit/OutputLevel.h"
#include "plugkit/ui/LevelBallistics.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <span>
#include <vector>

namespace plugkit::ui
{

// The Input History: what a time effect's view draws your sound from. Each reading of the processor's level feed (the
// input's level and the key's, in dBFS, once an editor tick) is kept with its age, newest last, until it is older than
// the longest a view shows or there are more than it keeps. The input's level is also shown with the meter ballistics
// (rising at once, falling at 20 dB/s), as the Field's input puck grows with it.
class InputHistory
{
public:
    struct Reading
    {
        double age = 0.0; // seconds since it was read
        double inputDb = levelFloorDb, keyDb = levelFloorDb;
    };

    // Keeps readings up to longestSeconds old, and at most mostReadings of them.
    InputHistory (double longestSeconds, std::size_t mostReadings) : longest (longestSeconds), most (mostReadings) {}

    // A reading of the level feed, seconds after the one before: every reading kept ages by seconds.
    void add (double inputDb, double keyDb, double seconds)
    {
        for (auto& r : kept)
            r.age += seconds;
        kept.push_back ({ 0.0, inputDb, keyDb });
        while (! kept.empty() && (kept.front().age > longest || kept.size() > most))
            kept.erase (kept.begin());
        shownInput = input.update (inputDb, seconds);
    }

    void clear()
    {
        kept.clear();
        input.reset();
        shownInput = levelFloorDb;
    }

    const std::vector<Reading>& readings() const { return kept; }
    // The input's level with the meter ballistics.
    double shownInputDb() const { return shownInput; }

    // Whether any reading up to withinSeconds old has the input or the key above aboveDb: sound a view still shows.
    bool hasSound (double withinSeconds, double aboveDb) const
    {
        return std::any_of (kept.begin(), kept.end(), [&] (const Reading& r) { return r.age <= withinSeconds && (r.inputDb > aboveDb || r.keyDb > aboveDb); });
    }

    // The readings up to spanSeconds old, laid across input.size() bins by age (the newest in the first), each bin the
    // loudest input and key read in it, levelFloorDb where none was. input and key are the same size.
    void bin (double spanSeconds, std::span<double> inputBins, std::span<double> keyBins) const
    {
        std::fill (inputBins.begin(), inputBins.end(), levelFloorDb);
        std::fill (keyBins.begin(), keyBins.end(), levelFloorDb);
        const auto count = static_cast<int> (inputBins.size());
        if (count == 0 || keyBins.size() != inputBins.size())
            return;
        for (const auto& r : kept)
            if (r.age <= spanSeconds)
            {
                const auto b = static_cast<std::size_t> (std::clamp (static_cast<int> (r.age / spanSeconds * count), 0, count - 1));
                inputBins[b] = std::max (inputBins[b], r.inputDb);
                keyBins[b] = std::max (keyBins[b], r.keyDb);
            }
    }

    // A level's envelope as a view draws it, from levels in dBFS binned by age (as bin lays them out): each bin's share
    // of a 60 dB scale (0 at -60 dBFS and below, 1 at 0 dBFS), averaged with the bins within reach of it, the nearer
    // weighing more (reach + 1 less the distance), so a phrase reads as one shape rather than as each reading's peak.
    // shape is levelsDb's size; with any other size it is left as it is.
    static void envelope (std::span<const double> levelsDb, std::span<double> shape, int reach = envelopeReach)
    {
        const auto count = static_cast<int> (levelsDb.size());
        if (shape.size() != levelsDb.size())
            return;
        const auto share = [] (double db) { return std::clamp ((db + 60.0) / 60.0, 0.0, 1.0); };
        for (int b = 0; b < count; ++b)
        {
            double sum = 0.0, weights = 0.0;
            for (int k = -reach; k <= reach; ++k)
                if (const int at = b + k; at >= 0 && at < count)
                {
                    const double weight = reach + 1 - std::abs (k);
                    sum += weight * share (levelsDb[static_cast<std::size_t> (at)]);
                    weights += weight;
                }
            shape[static_cast<std::size_t> (b)] = sum / weights;
        }
    }
    // How many bins either side envelope averages over unless told otherwise.
    static constexpr int envelopeReach = 4;

private:
    double longest;
    std::size_t most;
    std::vector<Reading> kept;
    LevelBallistics input;
    double shownInput = levelFloorDb;
};

} // namespace plugkit::ui
