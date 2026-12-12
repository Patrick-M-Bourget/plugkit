// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "HeroControl.h"

#include "../Fonts.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

HeroControl::HeroControl (const juce::String& t, const juce::String& h, float knobDiameter)
    : dial (knobDiameter, t), title (t), hint (h), diameter (knobDiameter)
{
    setName (t);
    dial.setTitle (t);
    dial.setArcColour (colour::curveMain);
    addAndMakeVisible (dial);
}

void HeroControl::setValueText (const juce::String& text)
{
    if (text != value)
    {
        value = text;
        repaint();
    }
}

void HeroControl::setHint (const juce::String& text)
{
    if (text != hint)
    {
        hint = text;
        repaint();
    }
}

void HeroControl::setEnds (const juce::String& low, const juce::String& high)
{
    lowEnd = low;
    highEnd = high;
    repaint();
}

void HeroControl::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (titleHeight + gap);
    const int side = dial.getIdealSize();
    dial.setBounds (area.removeFromTop (side).withSizeKeepingCentre (side, side));
}

void HeroControl::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setFont (sectionTitleFont());
    g.setColour (colour::text1);
    g.drawText (title.toUpperCase(), area.removeFromTop (titleHeight), juce::Justification::centred, false);
    area.removeFromTop (gap + dial.getIdealSize() + gap);
    g.setFont (font (size::fs5, Weight::semiBold));
    g.setColour (colour::curveMain);
    g.drawText (value, area.removeFromTop (valueHeight), juce::Justification::centred, false);
    g.setFont (font (size::fs2));
    g.setColour (colour::text3);
    g.drawText (hint, area.removeFromTop (hintHeight), juce::Justification::centred, true);
    if (lowEnd.isNotEmpty())
    {
        // The ends' words under the knob's two ends, where its arc starts and stops.
        const auto face = dial.getBounds().toFloat();
        const float cx = face.getCentreX();
        const float y = face.getY() + (face.getHeight() + diameter) / 2.0f - 6.0f;
        g.setFont (font (size::fs1, Weight::medium));
        g.setColour (colour::text3);
        g.drawText (lowEnd, juce::Rectangle<float> (0.0f, y, cx - 12.0f, 14.0f), juce::Justification::centredRight, false);
        g.drawText (highEnd, juce::Rectangle<float> (cx + 12.0f, y, static_cast<float> (getWidth()) - cx - 12.0f, 14.0f),
                    juce::Justification::centredLeft, false);
    }
}

} // namespace staple
