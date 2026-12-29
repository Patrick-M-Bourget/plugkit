// New in plugkit, lifted from comp1's plugin/MeterLabel.cpp (comp1 at 754016a), in namespace plugkit::ui.

#include "MeterLabel.h"
#include "OutputMeter.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace
{
// The kit's label style, letter-spaced as its uppercase text is.
juce::Font meterLabelFont() { return staple::labelFont().withExtraKerningFactor (staple::tokens::size::capsTracking); }
} // namespace

MeterLabel::MeterLabel (const juce::String& text)
{
    setText (text);
    setInterceptsMouseClicks (false, false);
    setAccessible (false);
}

void MeterLabel::setKeyListen (OutputMeter& meter, bool active)
{
    const char* caption = active ? "KEY" : "OUT";
    if (getName() != caption)
    {
        meter.resetPeaks();
        setText (caption);
    }
    meter.setTitle (active ? "Key Listen Output Meter" : "Output Meter");
}

void MeterLabel::paint (juce::Graphics& g)
{
    g.setFont (meterLabelFont());
    g.setColour (staple::tokens::colour::text3);
    g.drawText (getName(), getLocalBounds(), juce::Justification::centred, false);
}

int MeterLabel::textWidth() const { return staple::textWidth (meterLabelFont(), getName()); }

} // namespace plugkit::ui
