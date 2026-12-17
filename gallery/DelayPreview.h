#pragma once

#include "plugkit/ui/DelayVisualizer.h"
#include "plugkit/NoteValue.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace gallery::preview
{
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
        const auto frames = [&] (bool right) {
            const auto seconds = s.sync ? plugkit::noteSeconds (right ? s.noteRight : s.noteLeft, s.tempo)
                                        : (right ? s.timeRightMs : s.timeLeftMs) / 1000.0;
            return std::clamp (juce::roundToInt (seconds * rate), 1, capacity - 1);
        };
        const auto read = [&] (int channel, int delay) {
            return lines[static_cast<size_t> (channel)][static_cast<size_t> ((cursor + capacity - delay) % capacity)];
        };
        const bool dual = s.delayMode == Display::DelayMode::dual;
        const bool bounce = s.delayMode == Display::DelayMode::pingPong;
        const int left = frames (false), right = dual ? frames (true) : left;
        const auto input = s.freeze || (s.gateOn && inputDb < s.gateThresholdDb) ? 0.0 : std::pow (10.0, inputDb / 20);
        // Approximate broadband loss with a mid-band probe on each pass.
        const double gain = s.freeze ? 1.0 : bindings.loopGain (1000.0);
        const double l = read (0, left) * gain, r = read (1, right) * gain;
        const auto feedback = s.freeze ? 1.0 : s.feedback;
        const auto at = static_cast<size_t> (cursor);
        lines[0][at] = std::max (bounce && s.startRight ? 0.0 : input, feedback * (bounce ? r : l));
        lines[1][at] = std::max (bounce && ! s.startRight ? 0.0 : input, feedback * (bounce ? l : r));
        double peak = std::max (l, r);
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
