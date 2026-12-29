#pragma once

// New in plugkit, lifted from comp1's plugin/LevelHistory.h (comp1 at 754016a): a template over the plugin's record,
// reading a LevelHistorySource where comp1's reads its PluginProcessor, and ShownLevel a LevelReading, so a meter
// holds one without naming the record.

#include "EditorTick.h"
#include "LevelBallistics.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

namespace plugkit::ui
{

// What the editor's level history reads: a plugin's processor implements it from its Engine's history of Records, one
// per 16-sample run (a TapRing<Record, plugkit::runSamples>), on the message thread.
template <typename Record>
class LevelHistorySource
{
public:
    virtual ~LevelHistorySource() = default;

    // Copies up to maxRecords played since the last read, oldest first, and returns how many.
    virtual int readLevels (Record* destination, int maxRecords) = 0;
    // Drops what the history holds, so the next read returns only runs played after this.
    virtual void skipLevels() = 0;
    // The most one read can return, at the sample rate the processor was last prepared at.
    virtual int levelHistoryCapacity() const = 0;
};

// The editor's one reader of the level history, which the Engine allows one reader of: whatever in the editor shows
// levels over time (the Gain Reduction meters, the knobs' rings, the Level and Gain Reduction Graph) subscribes here
// rather than reading it. Opening, it drops what piled up while no editor read it (skipLevels), so it shows only runs
// completed after the editor opened. Each tick of the editor's it reads the history once, into a buffer of
// levelHistoryCapacity() records, and hands every record read to every subscriber, oldest first; it keeps the tick at
// its active rate while records arrive.
template <typename Record>
class LevelHistory : public EditorTick::Client
{
public:
    class Subscriber
    {
    public:
        virtual ~Subscriber() = default;
        // The records read this tick, oldest first, one per 16-sample run; never empty.
        virtual void levelsRead (std::span<const Record> records) = 0;
    };

    // Reads source's level history on the tick of editor, the EditorTick::Host, which adds it to its tick.
    LevelHistory (juce::Component& editor, LevelHistorySource<Record>& s) : EditorTick::Client (editor), source (s)
    {
        source.skipLevels();
    }

    // A subscriber gets every record read from then on until it unsubscribes, which it does before it goes.
    void subscribe (Subscriber& subscriber)
    {
        if (std::find (subscribers.begin(), subscribers.end(), &subscriber) == subscribers.end())
            subscribers.push_back (&subscriber);
    }
    void unsubscribe (Subscriber& subscriber)
    {
        subscribers.erase (std::remove (subscribers.begin(), subscribers.end(), &subscriber), subscribers.end());
    }

    // The editor's tick: reads the history and hands what it read on. Active while records arrive.
    void tick (double) override
    {
        // The capacity follows the sample rate the processor was last prepared at.
        buffer.resize (static_cast<std::size_t> (std::max (1, source.levelHistoryCapacity())));
        const int read = source.readLevels (buffer.data(), static_cast<int> (buffer.size()));
        arriving = read > 0;
        if (! arriving)
            return;
        const std::span<const Record> records (buffer.data(), static_cast<std::size_t> (read));
        // A copy, so a subscriber may unsubscribe as it's handed the records.
        for (auto* subscriber : std::vector<Subscriber*> (subscribers))
            subscriber->levelsRead (records);
    }
    bool isActive() const override { return arriving; }

private:
    LevelHistorySource<Record>& source;
    std::vector<Record> buffer;
    std::vector<Subscriber*> subscribers;
    bool arriving = false; // the last tick read records
};

// A level a meter shows each tick, whatever record it comes from.
class LevelReading
{
public:
    virtual ~LevelReading() = default;
    // The level to show, seconds after the last tick.
    virtual double next (double seconds) = 0;
};

// One reading of the level history's records (one of Record's levels, a double) as a meter shows it: subscribed to the
// history for its whole life, it keeps the loudest read since the last tick; each tick, next() gives the level to show,
// rising at once and falling at 20 dB/s (LevelBallistics), held within floor and ceiling, and starts again from floor.
// What the Gain Reduction meters, the knobs' rings and the Transfer Curve Graph's dot show.
template <typename Record>
class ShownLevel final : public LevelReading, private LevelHistory<Record>::Subscriber
{
public:
    ShownLevel (LevelHistory<Record>& h, double Record::* r, double low, double high = std::numeric_limits<double>::infinity(), bool smooth = true)
        : history (h), reading (r), floor (low), ceiling (high), loudest (low), smoothing (smooth)
    {
        history.subscribe (*this);
    }
    ~ShownLevel() override { history.unsubscribe (*this); }

    ShownLevel (const ShownLevel&) = delete;
    ShownLevel& operator= (const ShownLevel&) = delete;

    double next (double seconds) override
    {
        const double peak = std::min (loudest, ceiling);
        const double level = smoothing ? std::clamp (ballistics.update (peak, seconds), floor, ceiling) : peak;
        loudest = floor;
        return level;
    }

private:
    void levelsRead (std::span<const Record> records) override
    {
        for (const auto& record : records)
            loudest = std::max (loudest, record.*reading);
    }

    LevelHistory<Record>& history;
    double Record::* reading;
    const double floor, ceiling;
    LevelBallistics ballistics;
    double loudest; // since the last tick
    bool smoothing; // PeakMeter handles decay separately from held maxima.
};

} // namespace plugkit::ui
