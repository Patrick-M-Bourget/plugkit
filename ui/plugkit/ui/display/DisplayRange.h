#pragma once

// Copied from eq1's plugin/DisplayRange.h (eq1 at 9f171ae), taking any number of gains rather than eq1's 24 Band
// Slots; listed in eq1#231.

#include <optional>
#include <span>

namespace plugkit::ui::display
{

// The Display Ranges a display offers, in dB either side of 0 dB (the Display Range chip's menu).
inline constexpr int displayRanges[] = { 6, 12, 30 };

// The Display Range once the gains a display has to fit (one for each thing drawn, nothing for the
// ones that aren't) have gone from seen to now. When a gain has changed to strictly beyond rangeDb, the
// smallest of 6, 12 and 30 that fits every gain, or 30 when none does; otherwise rangeDb, even with a
// gain beyond it: it never zooms back in by itself. seen and now have the same length.
int fittedDisplayRangeDb (int rangeDb, std::span<const std::optional<double>> seen, std::span<const std::optional<double>> now);

} // namespace plugkit::ui::display
