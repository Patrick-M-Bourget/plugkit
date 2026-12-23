#pragma once

#include "staple/Tokens.h"
#include "staple/controls/HeroRow.h"

namespace plugkit::ui::compressor
{
// Release and Ratio reserve space for their rings.
inline constexpr float plainDiameter = 76.0f, ringDiameter = staple::tokens::knob::gain;

// The editor and standalone study share the same visual and keyboard order.
// Compact removes the outer pair without moving the other controls past one another.
inline void populateRow (staple::HeroRow& row, bool compact, staple::HeroControl& attack,
                         staple::HeroControl& ratio, staple::HeroControl& threshold,
                         staple::HeroControl& release, staple::HeroControl& colour)
{
    if (! compact) row.add (attack);
    row.add (ratio);
    row.add (threshold);
    row.add (release);
    if (! compact) row.add (colour);
}
} // namespace plugkit::ui::compressor
