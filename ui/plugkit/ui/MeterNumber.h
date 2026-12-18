#pragma once

// New in plugkit: a meter's reading as a number above its bar, as the Loudness Meter draws its Short-term loudness and,
// where a plugin asks for it (showNumberAbove), the Gain Reduction meter and the Output Meter draw theirs: one font,
// colour and height for every meter, so a row of meters reads as one ("−8.9" over LUFS, "2.4" over GR, "−0.8" over
// Out). The number has no unit: the meter's label under it names what it is.

#include <juce_graphics/juce_graphics.h>
#include <optional>

namespace plugkit::ui
{

// The row the number takes above a meter's bar, and the gap under it.
inline constexpr int meterNumberHeight = 14, meterNumberGap = 2;

// A level in dB (or LUFS) as a meter's number: one decimal, a true minus, no unit and no plus ("−14.2", "2.4", "0.0"),
// and "−inf" for silence (not finite).
juce::String meterNumberText (double value);

// Draws text centred in area, the row above a meter's bar, in the meters' number font and colour (fs1, text2).
void paintMeterNumber (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, std::optional<juce::Colour> ink = {});

} // namespace plugkit::ui
