#pragma once

#include "staple/Tokens.h"

namespace plugkit::ui::compressor
{
// Release and Ratio reserve space for their rings.
inline constexpr float plainDiameter = 76.0f, ringDiameter = staple::tokens::knob::gain;
} // namespace plugkit::ui::compressor
