#pragma once

// The tests' shared helpers, copied from eq1's tests/engine/Measure.h (eq1 at dbb1127); listed in eq1#231. What the
// filter pieces are driven with (every Shape and Stereo Placement) and a Cascade run as eq1's Band runs it. The
// signals and measurements any plugin's tests share (seeded noise, magnitude and phase, impulse responses) are
// plugkit::test_support's, in plugkit/test/Signals.h and plugkit/test/Measure.h.

#include "plugkit/BandShape.h"
#include "plugkit/Biquad.h"
#include "plugkit/Placement.h"
#include "plugkit/ShapeDesign.h"
#include "plugkit/test/Measure.h"
#include "plugkit/test/Signals.h"

#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <vector>

namespace plugkit::test
{

// Every Shape and every Stereo Placement, in their enums' order.
inline constexpr std::array allShapes = { Shape::Bell,  Shape::LowShelf, Shape::LowCut,    Shape::HighShelf, Shape::HighCut,
                                          Shape::Notch, Shape::BandPass, Shape::TiltShelf, Shape::FlatTilt,  Shape::AllPass };
inline constexpr std::array allPlacements = { StereoPlacement::Stereo, StereoPlacement::Left, StereoPlacement::Right,
                                              StereoPlacement::Mid, StereoPlacement::Side };

inline BandShape bellBand (double frequency, double gain, double q)
{
    return { .shape = Shape::Bell, .gain = gain, .frequency = frequency, .q = q };
}

// Runs samples through a cascade in place, one BiquadState per section, in float between sections as eq1's Band
// does. states holds the sections' states from one call to the next.
inline void runCascade (const Cascade& cascade, std::array<BiquadState, maxSections>& states, std::vector<float>& samples)
{
    for (size_t s = 0; s < static_cast<size_t> (cascade.count); ++s)
        for (auto& sample : samples)
            sample = states[s].process (cascade.sections[s], sample);
}

// The response to a unit impulse of a cascade, run as runCascade runs it until it has decayed (test_support's
// impulseResponse).
inline std::vector<float> impulseResponse (const Cascade& cascade)
{
    std::array<BiquadState, maxSections> states {};
    std::vector<float> block;
    return impulseResponse ([&] (float* samples, int count) {
        block.assign (samples, samples + count);
        runCascade (cascade, states, block);
        std::copy (block.begin(), block.end(), samples);
    });
}

} // namespace plugkit::test
