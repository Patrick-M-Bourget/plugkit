#pragma once

#include "plugkit/NoteValue.h"
#include "plugkit/ui/ReverbVisualizer.h"

namespace gallery::preview
{
// Reverb1 caps the effective hold at one second even for longer notes.
inline double gateHoldMs (double freeMs, bool sync, int note, double bpm)
{
    if (! sync) return freeMs;
    return std::clamp (1000.0 * plugkit::noteSeconds (plugkit::noteValueAt (note, 18), bpm), 10.0, 1000.0);
}

// A silent impulse train with a 60 dB decay time. Delay each excitation,
// so changing pre-delay cannot rewind a tail already in flight.
struct ReverbTail
{
    using Levels = plugkit::ui::ReverbVisualizer::Levels;
    Levels advance (double seconds, double delay, double decay, bool freeze, bool bypass)
    {
        if (bypass)
        {
            *this = {};
            return { -90, -90, -90 };
        }
        if (freeze) return { -90, -90, level };
        if (decay < 20.0)
            level = std::max (-90.0, level - 60 * seconds / std::max (0.2, decay));
        if (untilHit <= 0)
        {
            pending = delay;
            untilHit += 3;
            age = 0;
        }
        if (pending >= 0)
        {
            if (pending <= seconds * 0.5)
            {
                level = -10;
                pending = -1;
            }
            else
                pending = std::max (0.0, pending - seconds);
        }
        const double input = std::max (-90.0, -6.0 - age * 95);
        age += seconds;
        untilHit -= seconds;
        return { input, input, level };
    }
    double age = 0, untilHit = 0, pending = -1, level = -90;
};
}
