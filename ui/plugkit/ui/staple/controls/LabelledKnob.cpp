// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

LabelledKnob::LabelledKnob (juce::RangedAudioParameter& p, const juce::String& labelText, float diameter, Reading r,
                            const juce::String& hintText)
    : parameter (p), dial (diameter, p.getName (64)), attachment (p, dial), label (labelText), hint (hintText),
      reading (std::move (r)), accent (colour::curveMain), hasHint (hintText.isNotEmpty())
{
    setName (p.getName (64));
    dial.setTitle (p.getName (64));
    dial.setTooltip (p.getName (64));
    dial.setArcColour (accent);
    dial.onValueChange = [this] { repaint(); };
    addAndMakeVisible (dial);
}

int LabelledKnob::idealHeight() const
{
    return labelHeight + gap + dial.getIdealSize() + gap + valueHeight + (hasHint ? hintHeight : 0);
}

juce::String LabelledKnob::valueText() const
{
    if (off != nullptr && off())
        return "Off";
    if (text != nullptr)
        return text();
    const double plain = parameter.convertFrom0to1 (parameter.getValue());
    if (reading != nullptr)
        return reading (plain);
    return parameter.getText (parameter.getValue(), 64);
}

void LabelledKnob::setHint (const juce::String& newHint)
{
    if (newHint != hint)
    {
        hint = newHint;
        hasHint = hasHint || hint.isNotEmpty();
        repaint();
    }
}

void LabelledKnob::setAccent (juce::Colour colour)
{
    if (colour == accent)
        return;
    accent = colour;
    dial.setArcColour (colour);
    repaint();
}

void LabelledKnob::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (labelHeight + gap);
    const int side = dial.getIdealSize();
    dial.setBounds (area.removeFromTop (side).withSizeKeepingCentre (side, side));
}

void LabelledKnob::paint (juce::Graphics& g)
{
    const bool live = isEnabled() && dial.isEnabled() && ! (off != nullptr && off());
    auto area = getLocalBounds();
    const auto dimmed = colour::text3.withMultipliedAlpha (tokens::readout::offAlpha);
    g.setFont (readoutLabelFont());
    g.setColour (live ? tokens::readout::label : dimmed);
    g.drawText (label, area.removeFromTop (labelHeight), juce::Justification::centred, false);
    area.removeFromTop (gap + dial.getIdealSize() + gap);
    g.setFont (readoutValueFont());
    g.setColour (live ? tokens::readout::value : dimmed);
    g.drawText (valueText(), area.removeFromTop (valueHeight), juce::Justification::centred, false);
    if (hasHint)
    {
        g.setFont (readoutLabelFont());
        g.setColour (tokens::readout::hint);
        g.drawText (hint, area.removeFromTop (hintHeight), juce::Justification::centred, true);
    }
}

} // namespace staple
