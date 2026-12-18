#pragma once

// The kit's icon for a Shape, as the Band panel's Shape selector and the Hover Card show it. Copied from eq1's
// plugin/ShapeIcon.h (eq1 at d715e43); listed in eq1#231.

#include "plugkit/BandShape.h"
#include "plugkit/ui/staple/Icons.h"

namespace staple { class Knob; }

namespace plugkit::ui::eq
{

staple::Icon shapeIcon (Shape shape);

// The same moving frequency and bandwidth cues for EQ bands and detector filters.
enum class BandGlyph { frequency, q };
void setBandGlyph (staple::Knob& knob, BandGlyph glyph);

} // namespace plugkit::ui::eq
