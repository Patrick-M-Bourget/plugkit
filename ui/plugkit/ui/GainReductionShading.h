#pragma once

// New in plugkit, lifted from comp1's plugin/GainReductionShading.h (comp1 at 754016a), in namespace plugkit::ui.

namespace plugkit::ui
{

// How strongly the Level and Gain Reduction Graph and the Spectrum display shade the Gain Reduction's area, as an
// alpha: faint enough that the grid and the lines show through it. Both displays dim it further under Global Bypass.
inline constexpr float gainReductionShadingAlpha = 0.35f;

} // namespace plugkit::ui
