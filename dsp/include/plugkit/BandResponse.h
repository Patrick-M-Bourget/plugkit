#pragma once

// A Band's response, for drawing its curve: from the same filter design the Band runs (designBand), so a display and
// the sound agree. Copied from eq1's engine/src/Response.cpp (eq1 at d715e43, bandResponseDb) and
// engine/include/eq1/Settings.h (hasGain, hasDynamics); listed in eq1#231.

#include "plugkit/Band.h"
#include "plugkit/ShapeDesign.h"
#include "plugkit/Units.h"

#include <cmath>

namespace plugkit
{

// Cuts, Notch, Band Pass and All Pass have no Gain: a Band with one of them keeps its stored Gain and ignores it.
inline bool hasGain (Shape shape)
{
    return shape == Shape::Bell || shape == Shape::LowShelf || shape == Shape::HighShelf || shape == Shape::TiltShelf
           || shape == Shape::FlatTilt;
}

// The Shapes that can be dynamic: those with a Gain to move.
inline bool hasDynamics (Shape shape) { return hasGain (shape); }

// The magnitude in dB the Band applies at count frequencies (Hz), into db, whether or not it is in use or Bypassed,
// its Gain held to +/-30 dB. Designs the filter once; doesn't allocate.
inline void bandResponseDb (const BandSettings& band, const double* frequencies, double* db, int count, double sampleRate)
{
    const auto cascade = designBand (bandShape (band), sampleRate);
    for (int i = 0; i < count; ++i)
        db[i] = gainToDecibels (std::abs (responseAt (cascade, frequencies[i], sampleRate)));
}

inline double bandResponseDb (const BandSettings& band, double frequency, double sampleRate)
{
    double db = 0.0;
    bandResponseDb (band, &frequency, &db, 1, sampleRate);
    return db;
}

} // namespace plugkit
