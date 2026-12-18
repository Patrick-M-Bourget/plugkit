// New in plugkit: see MeterNumber.h.

#include "MeterNumber.h"

#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/Tokens.h"

#include <cmath>

namespace plugkit::ui
{

juce::String meterNumberText (double value)
{
    if (! std::isfinite (value))
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "inf";
    return valueText::signedDb (value, { .decimals = 1, .unit = false, .plus = false });
}

void paintMeterNumber (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text, std::optional<juce::Colour> ink)
{
    g.setFont (staple::font (staple::tokens::size::fs1));
    g.setColour (ink.value_or (staple::tokens::colour::text2));
    g.drawText (text, area, juce::Justification::centred, false);
}

} // namespace plugkit::ui
