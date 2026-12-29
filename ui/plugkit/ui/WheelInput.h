#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui
{
// Inside a scrolling viewport, only an explicit Shift or Alt wheel edits a value.
// Ignore momentum, horizontal motion and scrolling during a drag everywhere.
bool wheelTargetsValue (const juce::MouseEvent&, const juce::MouseWheelDetails&);
} // namespace plugkit::ui
