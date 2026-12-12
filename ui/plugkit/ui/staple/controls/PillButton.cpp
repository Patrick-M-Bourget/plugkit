// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "PillButton.h"

#include "../Fonts.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

namespace
{
juce::Font pillButtonFont() { return font (size::fs3, Weight::medium); }
} // namespace

PillButton::PillButton (const juce::String& name, juce::Colour lit) : juce::Button (name), litColour (lit)
{
    setTitle (name);
    setWantsKeyboardFocus (true);
}

int PillButton::idealWidth() const { return textWidth (pillButtonFont(), getButtonText()) + 2 * tokens::controls::pillPadding; }

void PillButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    g.setColour (on ? litColour.withAlpha (0.16f) : (highlighted || down ? colour::fill2 : colour::fill1));
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    g.setColour (on ? litColour.withAlpha (0.65f) : (hasKeyboardFocus (false) ? colour::focus : colour::line3));
    g.drawRoundedRectangle (r, r.getHeight() / 2.0f, 1.0f);
    g.setFont (pillButtonFont());
    g.setColour (on ? litColour : colour::text1);
    g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
}

} // namespace staple
