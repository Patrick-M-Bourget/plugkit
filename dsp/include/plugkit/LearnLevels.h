#pragma once

#include <plugkit/OutputLevelTap.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace plugkit::learn
{
// Fixed-address, single-producer slot. The owner serializes handoff outside
// process(), passing a slot reference and generation. Reject stale generations
// before borrowing view(). Return every borrower before reset or destruction.
// No internal synchronization. An overrun invalidates the entire capture.
class Capture
{
public:
    explicit Capture (std::size_t capacity) : storage (capacity) {}
    Capture (const Capture&) = delete;
    Capture& operator= (const Capture&) = delete;
    Capture (Capture&&) = delete;
    Capture& operator= (Capture&&) = delete;

    bool push (std::span<const float> block) noexcept
    {
        if (failed || block.size() > storage.size() - used)
        {
            failed = true;
            return false;
        }
        std::copy (block.begin(), block.end(), storage.begin() + static_cast<std::ptrdiff_t> (used));
        used += block.size();
        return true;
    }

    // Owner only, after producer and reader have returned the slot.
    void reset() noexcept { used = 0; failed = false; }
    bool overflow() const noexcept { return failed; }
    std::span<const float> view() const noexcept
    {
        return failed ? std::span<const float> {} : std::span<const float> { storage.data(), used };
    }

private:
    std::vector<float> storage;
    std::size_t used = 0;
    bool failed = false;
};

// Half-open sample coordinates on a captured detector trace already in dB.
// Never substitute source amplitude for a processor's actual detector.
struct Mark { std::size_t first, end; };
inline std::optional<double> markedPeakDb (std::span<const float> detectorDb, Mark mark) noexcept
{
    if (mark.first >= mark.end || mark.end > detectorDb.size()) return {};
    double peak = detectorDb[mark.first];
    for (std::size_t i = mark.first; i < mark.end; ++i)
    {
        if (! std::isfinite (detectorDb[i])) return {};
        peak = std::max (peak, static_cast<double> (detectorDb[i]));
    }
    return peak;
}

enum class Quality { incomplete, invalid, silent, measured };
struct Frame
{
    double rmsDb, peakDb, rms300Db;
    bool active;
};

struct Levels
{
    Quality quality = Quality::incomplete;
    double peak = -150, anchor = -150, range = 0, activePeak = -150, p10 = 0, p90 = 0;
    int active = 0, stable = 0;
    bool clipped = false;
    int aboveMinus60 = 0;
    std::optional<double> stableRms;
    std::vector<Frame> frames;

    // Call only with comparable measurements from the same chain.
    bool exceeds (const Levels& reference, double marginDb) const noexcept
    {
        return peak > reference.peak + marginDb || anchor > reference.anchor + marginDb;
    }
};

inline double quantile (std::vector<double> values, double p)
{
    if (values.empty() || ! (p >= 0 && p <= 1)) return 0;
    std::sort (values.begin(), values.end());
    const auto z = static_cast<double> (values.size() - 1) * p;
    const auto i = static_cast<std::size_t> (z);
    return std::lerp (values[i], values[std::min (i + 1, values.size() - 1)], z - static_cast<double> (i));
}

// Worker only. Input is mono, in complete 20 ms frames. The caller selects
// the window length. Frames remain available to marked-level clients even
// when the unmarked activity profile lacks contrast. No threshold or identity.
inline Levels measure (std::span<const float> audio, int rate, int seconds = 4)
{
    Levels result;
    if (rate < 8000 || rate > 192000 || rate % 50 || seconds < 1 || seconds > 12)
    {
        result.quality = Quality::invalid;
        return result;
    }
    if (audio.size() != static_cast<std::size_t> (rate * seconds)) return result;
    const int width = rate / 50;
    const auto db = [] (double x) { return 20 * std::log10 (std::max (3.162277660168379e-8, x)); };
    OutputLevelTap tap;
    tap.prepare (rate);
    std::vector<double> all, active, stable;
    double peak = 0;
    for (int n = 0; n < seconds * 50; ++n)
    {
        const float* data = audio.data() + n * width;
        double energy = 0;
        for (int i = 0; i < width; ++i)
        {
            const double x = data[i];
            if (! std::isfinite (x))
            {
                result = {};
                result.quality = Quality::invalid;
                return result;
            }
            peak = std::max (peak, std::abs (x));
            energy += x * x;
        }
        tap.process (data, width);
        const auto level = tap.read();
        all.push_back (db (std::sqrt (energy / width)));
        result.frames.push_back ({ all.back(), level.peakDb, level.rmsDb, false });
    }
    result.peak = db (peak);
    result.anchor = quantile (all, .95);
    result.range = result.anchor - quantile (all, .1);
    int count = 0;
    for (std::size_t i = 0; i < result.frames.size(); ++i)
    {
        auto& f = result.frames[i];
        f.active = f.rmsDb >= result.anchor - 18;
        count += f.active;
        if (i >= 15) count -= result.frames[i - 15].active;
        if (! f.active) continue;
        active.push_back (f.rmsDb);
        result.activePeak = std::max (result.activePeak, f.peakDb);
        if (i >= 14 && count >= 10) stable.push_back (f.rms300Db);
    }
    result.clipped = peak >= 1;
    result.aboveMinus60 = static_cast<int> (std::count_if (all.begin(), all.end(), [] (double v) { return v > -60; }));
    result.quality = result.clipped ? Quality::invalid : peak == 0.0 ? Quality::silent : Quality::measured;
    if (result.quality == Quality::silent)
    {
        for (auto& f : result.frames) f.active = false;
        result.activePeak = -150;
        return result;
    }
    result.active = static_cast<int> (active.size());
    result.p10 = quantile (active, .1);
    result.p90 = quantile (active, .9);
    result.stable = static_cast<int> (stable.size());
    if (! stable.empty()) result.stableRms = quantile (stable, .5);
    return result;
}
} // namespace plugkit::learn
