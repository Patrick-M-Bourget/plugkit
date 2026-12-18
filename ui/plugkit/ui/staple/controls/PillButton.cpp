// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "PillButton.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

namespace
{
juce::Font pillButtonFont() { return font (size::fs3, Weight::medium); }
// The compact form's icon and the space around its text.
constexpr float compactIconSize = 12.0f, compactIconGap = 5.0f;
constexpr int compactPadding = 11;
} // namespace

PillButton::PillButton (const juce::String& name, juce::Colour lit) : juce::Button (name), litColour (lit)
{
    setTitle (name);
    setWantsKeyboardFocus (true);
}

void PillButton::mouseDown (const juce::MouseEvent& e)
{
    if (! (momentaryHold && getClickingTogglesState() && ! getToggleState() && isEnabled() && e.mods.isLeftButtonDown()))
    {
        juce::Button::mouseDown (e);
        return;
    }
    // On at once, so a hold sounds from the press; the Button's own click never runs for this press.
    heldOn = true;
    setState (buttonDown);
    // With a notification, as a click sends: onClick and the listeners hear it.
    setToggleState (true, juce::sendNotification);
}

void PillButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! heldOn)
        juce::Button::mouseDrag (e);
}

void PillButton::mouseUp (const juce::MouseEvent& e)
{
    if (! heldOn)
    {
        juce::Button::mouseUp (e);
        return;
    }
    heldOn = false;
    setState (isMouseOver() ? buttonOver : buttonNormal);
    if (e.getLengthOfMousePress() < tokens::controls::momentaryHoldMs)
        return;
    setToggleState (false, juce::sendNotification);
}

void PillButton::setCompact (std::optional<Icon> icon)
{
    compact = true;
    compactIcon = icon;
    repaint();
}

int PillButton::idealWidth() const
{
    if (compact)
        return textWidth (labelFont(), getButtonText()) + 2 * compactPadding
               + (compactIcon ? juce::roundToInt (compactIconSize + compactIconGap) : 0);
    return textWidth (pillButtonFont(), getButtonText()) + 2 * tokens::controls::pillPadding;
}

void PillButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto accent = staple::LookAndFeel::accent (*this, colour::structureLit);
    const bool useAccent = isColourSpecified (staple::LookAndFeel::accentId)
                           || (litColour == colour::curveMain && getLookAndFeel().isColourSpecified (staple::LookAndFeel::accentId));
    const auto activeInk = useAccent ? accent.interpolatedWith (colour::text1, 0.20f) : litColour;
    const bool on = getToggleState();
    if (auto* parent = getParentComponent(); parent && parent->getProperties().contains ("stapleFooter"))
    {
        g.setFont (labelFont());
        g.setColour ((on ? accent : (highlighted || down ? colour::text1 : colour::refinedLabel))
                         .withMultipliedAlpha (isEnabled() ? 1.0f : tokens::motion::disabledAlpha));
        g.drawText (getButtonText(), r, juce::Justification::centred, false);
        return;
    }
    const bool refined = staple::LookAndFeel::usesRefinedSurfaces (*this);
    const float alpha = refined && ! isEnabled() ? tokens::motion::disabledAlpha : 1.0f;
    if (refined)
    {
        const auto tint = on ? activeInk : accent;
        const auto top = staple::LookAndFeel::surface (*this, colour::refinedFaceTop).interpolatedWith (tint, down ? 0.22f : highlighted ? 0.14f : on ? 0.09f : 0.0f);
        g.setGradientFill (juce::ColourGradient::vertical (top, r.getY(), staple::LookAndFeel::surface (*this, colour::refinedFaceEdge), r.getBottom()));
    }
    else
        g.setColour (on ? litColour.withAlpha (0.16f) : (highlighted || down ? colour::fill2 : colour::fill1));
    if (alpha < 1.0f) g.setOpacity (alpha);
    g.fillRoundedRectangle (r, r.getHeight() / 2.0f);
    const auto rim = refined ? staple::LookAndFeel::surface (*this, colour::refinedFaceEdge).interpolatedWith (accent, 0.45f) : colour::line3;
    g.setColour ((on ? activeInk.withAlpha (0.65f) : hasKeyboardFocus (false) ? colour::focus : rim).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, r.getHeight() / 2.0f, 1.0f);
    const auto ink = (on ? activeInk : (compact ? (highlighted || down ? colour::text1 : colour::text2) : colour::text1)).withMultipliedAlpha (alpha);
    if (compact)
    {
        auto area = getLocalBounds().toFloat().reduced (static_cast<float> (compactPadding), 0.0f);
        if (compactIcon)
        {
            drawIcon (g, *compactIcon, area.removeFromLeft (compactIconSize).withSizeKeepingCentre (compactIconSize, compactIconSize), ink);
            area.removeFromLeft (compactIconGap);
        }
        g.setFont (labelFont());
        g.setColour (ink);
        g.drawText (getButtonText(), area, juce::Justification::centredLeft, false);
        return;
    }
    g.setFont (pillButtonFont());
    g.setColour (ink);
    g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
}

} // namespace staple
