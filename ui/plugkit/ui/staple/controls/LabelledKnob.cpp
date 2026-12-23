// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

LabelledKnob::LabelledKnob (juce::RangedAudioParameter& p, const juce::String& labelText, float diameter, Reading r,
                            const juce::String& hintText)
    : parameter (&p), dial (diameter, p.getName (64)), attachment (std::in_place, p, dial), label (labelText), hint (hintText),
      reading (std::move (r)), accent (colour::curveMain)
{
    setName (p.getName (64));
    setTitle (p.getName (64));
    dial.setTitle (p.getName (64));
    dial.setArcColour (accent);
    // The Readout reads as the knob's words do ("Off", a plugin's own reading).
    dial.spokenValue = [this] (double) { return valueText(); };
    dial.onValueChange = [this] { repaint(); };
    addAndMakeVisible (dial);
    nameSpot.setInterceptsMouseClicks (false, false);
    nameSpot.setAccessible (false);
    addAndMakeVisible (nameSpot);
    dial.setLabel (&nameSpot);
    setHelp (*this, hint);
}

void LabelledKnob::retarget (juce::RangedAudioParameter& next, Reading format)
{
    if (parameter == &next) return;
    dial.cancelUserEdit();
    attachment.reset();
    parameter = &next;
    reading = std::move (format);
    setName (next.getName (64));
    setTitle (getName());
    dial.setName (getName());
    dial.setTitle (getName());
    attachment.emplace (next, dial);
    repaint();
}

juce::String LabelledKnob::valueText() const
{
    if (off != nullptr && off())
        return "Off";
    if (text != nullptr)
        return text();
    const double plain = parameter->convertFrom0to1 (parameter->getValue());
    if (reading != nullptr)
        return reading (plain);
    return parameter->getText (parameter->getValue(), 64);
}

void LabelledKnob::setHint (const juce::String& newHint)
{
    hint = newHint;
    setHelp (*this, hint);
}

void LabelledKnob::setAccent (juce::Colour colour)
{
    if (colour == accent)
        return;
    accent = colour;
    dial.setArcColour (colour);
    repaint();
}

void LabelledKnob::alignInColumn (juce::Rectangle<int> column, int faceCentreY, int labelY)
{
    const int side = dial.getIdealSize();
    const int top = faceCentreY - side / 2;
    setLabelGap (labelY - top - side);
    setBounds (column.getX(), top, column.getWidth(), idealHeight());
}

void LabelledKnob::resized()
{
    auto area = getLocalBounds();
    const int side = dial.getIdealSize();
    dial.setBounds (area.removeFromTop (side).withSizeKeepingCentre (side, side));
    area.removeFromTop (labelGap);
    nameSpot.setBounds (area.removeFromTop (labelHeight));
}

void LabelledKnob::paint (juce::Graphics& g)
{
    const bool live = isEnabled() && dial.isEnabled() && ! (off != nullptr && off());
    const bool refined = dial.getLook() == Knob::Look::refined;
    paintKnobName (g, { label, live, KnobName::Size::small, refined, refined && dial.isLit() }, nameSpot.getBounds());
}

void LabelledKnob::setLook (Knob::Look look, std::optional<Icon> glyph)
{
    dial.setLook (look);
    dial.setGlyph (glyph);
    dial.onLitChange = [this] { repaint (nameSpot.getBounds()); };
    repaint();
}

void paintKnobName (juce::Graphics& g, const KnobName& name, juce::Rectangle<int> area)
{
    if (name.refined)
    {
        namespace refined = tokens::knob::refined;
        g.setFont (font (refined::labelSize, Weight::bold).withExtraKerningFactor (refined::labelTracking));
        g.setColour (! name.live ? colour::refinedLabel.withMultipliedAlpha (tokens::readout::offAlpha)
                     : name.lit  ? colour::text1
                                 : colour::refinedLabel);
        g.drawText (name.name.toUpperCase(), area, juce::Justification::centredTop, false);
        return;
    }
    const bool hero = name.size == KnobName::Size::hero;
    const auto dimmed = colour::text3.withMultipliedAlpha (tokens::readout::offAlpha);
    g.setFont (hero ? readoutValueFont() : readoutLabelFont());
    g.setColour (! name.live ? dimmed : hero ? colour::text2 : tokens::readout::label);
    g.drawText (name.name, area, juce::Justification::centredTop, false);
}

} // namespace staple
