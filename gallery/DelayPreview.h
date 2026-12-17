#pragma once

#include "plugkit/ui/DelayVisualizer.h"
#include "plugkit/NoteValue.h"
#include "plugkit/Saturation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include "plugkit/ui/SetTogether.h"
#include "plugkit/ui/EditHistory.h"

namespace gallery::preview
{
// Match delay1's four-interval average and logarithmic note selection.
struct DelayTapTempo
{
    std::optional<double> previous;
    std::array<double, 4> intervals {};
    size_t next = 0, count = 0;

    void tap (double seconds, const plugkit::ui::DelayVisualizer::Bindings& bindings, plugkit::ui::EditHistory& history,
              juce::RangedAudioParameter& rightNote, juce::RangedAudioParameter& rightTime)
    {
        const double gap = seconds - previous.value_or (seconds);
        previous = seconds;
        if (gap <= 0 || gap > 2)
        {
            count = next = 0;
            return;
        }
        intervals[next] = gap;
        next = (next + 1) % intervals.size();
        count = std::min (count + 1, intervals.size());
        double mean = 0;
        for (size_t i = 0; i < count; ++i)
            mean += intervals[i] / static_cast<double> (count);

        const auto settings = bindings.read();
        float value = std::clamp (static_cast<float> (1000 * mean), 1.0f, 4000.0f);
        if (settings.sync)
        {
            constexpr int notes = plugkit::ui::DelayVisualizer::noteCount;
            double best = 100;
            for (int i = 0; i < notes; ++i)
            {
                const double duration = plugkit::noteSeconds (plugkit::noteValueAt (i, notes), settings.tempo);
                const double distance = std::abs (std::log (duration / mean));
                if (distance < best)
                {
                    best = distance;
                    value = static_cast<float> (i);
                }
            }
        }
        auto& left = settings.sync ? bindings.note : bindings.milliseconds;
        auto& right = settings.sync ? rightNote : rightTime;
        history.beginTransaction();
        plugkit::ui::setTogether ({ { &left, left.convertTo0to1 (value) }, { &right, right.convertTo0to1 (value) } });
        history.endTransaction();
    }
};

// Silent peak envelopes at the Gallery's display rate. Keep a separate
// delay line per side so changing the right time leaves the left intact.
struct DelayPreview
{
    using Display = plugkit::ui::DelayVisualizer;
    static constexpr int rate = 30;
    static constexpr int capacity = 8 * rate + 1;
    std::array<std::array<double, capacity>, 2> lines {};
    int cursor = 0;

    Display::Levels advance (const Display::Bindings& bindings, double inputDb, bool bypass)
    {
        const auto s = bindings.read();
        if (bypass)
        {
            lines = {};
            return { inputDb, inputDb, -100 };
        }
        const bool single = s.delayMode == Display::DelayMode::single;
        const bool dual = s.delayMode == Display::DelayMode::dual;
        const auto frames = [&] (bool rightChannel) {
            const bool right = dual && rightChannel;
            const auto seconds = s.sync ? plugkit::noteSeconds (right ? s.noteRight : s.noteLeft, s.tempo)
                                        : (right ? s.timeRightMs : s.timeLeftMs) / 1000.0;
            const double offset = single ? s.spreadMs * (rightChannel ? -0.001 : 0.001) : 0.0;
            return std::clamp (juce::roundToInt ((std::min (8.0, seconds) + offset) * rate), 1, capacity - 1);
        };
        const auto read = [&] (int channel, int delay) {
            return lines[static_cast<size_t> (channel)][static_cast<size_t> ((cursor + capacity - delay) % capacity)];
        };
        const bool bounce = s.delayMode == Display::DelayMode::pingPong;
        const int left = frames (false), right = frames (true);
        const auto input = s.freeze || (s.gateOn && inputDb < s.gateThresholdDb) ? 0.0 : std::pow (10.0, inputDb / 20);
        // Approximate broadband loss with a mid-band probe on each pass.
        const double gain = s.freeze ? 1.0 : bindings.loopGain (1000.0);
        // The first echo reaches the meter before the loop stage. Filter and
        // soft-limit only the feedback, bypassing both while frozen.
        const auto stage = [&] (double sample) { return s.freeze ? sample : plugkit::saturation::shape (sample * gain); };
        const double rawLeft = read (0, left), rawRight = read (1, right);
        const double l = stage (rawLeft), r = stage (rawRight);
        const auto feedback = s.freeze ? 1.0 : s.feedback;
        const auto at = static_cast<size_t> (cursor);
        const double cross = bounce ? s.cross : 0.0;
        lines[0][at] = std::max (bounce && s.startRight ? 0.0 : input, feedback * std::lerp (l, r, cross));
        lines[1][at] = std::max (bounce && ! s.startRight ? 0.0 : input, feedback * std::lerp (r, l, cross));
        double peak = std::max (rawLeft, rawRight);
        if (s.taps)
        {
            const auto value = [] (const auto& p) { return p.convertFrom0to1 (p.getValue()); };
            const int count = juce::roundToInt (value (bindings.tapCount));
            for (int i = 0; i < count; ++i)
            {
                const auto& tap = bindings.taps[static_cast<size_t> (i)];
                const double fraction = value (*tap.fraction);
                const auto early = std::max (read (0, std::max (1, juce::roundToInt (left * fraction))),
                                             read (1, std::max (1, juce::roundToInt (right * fraction))));
                peak = std::max (peak, early * value (*tap.level));
            }
        }
        cursor = (cursor + 1) % capacity;
        return { inputDb, inputDb, 20 * std::log10 (std::max (1.0e-5, peak)) };
    }
};
} // namespace gallery::preview
