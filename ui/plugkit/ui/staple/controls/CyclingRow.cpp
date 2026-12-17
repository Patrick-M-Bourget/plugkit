#include "CyclingRow.h"
#include "../Fonts.h"
#include "../Light.h"
#include "../LookAndFeel.h"
#include "../Tokens.h"

namespace staple
{
namespace colour = tokens::colour;
namespace size = tokens::size;

CyclingRow::CyclingRow (const juce::String& title, const juce::String& l) : juce::ComboBox (title), label (l)
{
    setTitle (title);
    // The row draws its value itself.
    setColour (juce::ComboBox::textColourId, colour::text1.withAlpha (0.0f));
    setHasFocusOutline (true);
    setMouseClickGrabsKeyboardFocus (false);
    setRepaintsOnMouseActivity (true);
}

int CyclingRow::nextIndex() const
{
    const int n = getNumItems();
    if (n == 0)
        return -1;
    return getSelectedItemIndex() < 0 ? n - 1 : (getSelectedItemIndex() + n - 1) % n;
}

void CyclingRow::cycle()
{
    if (isEnabled() && getNumItems() > 0)
        setSelectedItemIndex (nextIndex(), juce::sendNotificationSync);
}

void CyclingRow::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
        cycle();
}

bool CyclingRow::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    if ((code == juce::KeyPress::spaceKey || code == juce::KeyPress::returnKey) && ! key.getModifiers().isAnyModifierKeyDown())
    {
        staple::LookAndFeel::keyUsed (*this);
        cycle();
        return true;
    }
    return juce::ComboBox::keyPressed (key);
}

void CyclingRow::paint (juce::Graphics& g)
{
    const float alpha = staple::enabledAlpha (*this);
    if (isMouseOver (true))
    {
        g.setColour (staple::LookAndFeel::accent (*this, colour::text1).withAlpha (0.09f * alpha));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), size::r2);
    }
    auto area = getLocalBounds().reduced (8, 0);
    const auto left = area.removeFromLeft (area.getWidth() / 2);
    g.setFont (staple::font (size::fs3));
    g.setColour (colour::text3.withMultipliedAlpha (alpha));
    g.drawText (label, left, juce::Justification::centredLeft, true);
    g.setColour (colour::text1.withMultipliedAlpha (alpha));
    g.drawText (getText(), area, juce::Justification::centredRight, true);
}

} // namespace staple
