// Copied from eq1's plugin/staple/controls/IconButton.cpp (eq1 at dbb1127); listed in eq1#231.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "IconButton.h"

#include "../Light.h"

namespace staple
{

namespace
{
namespace colour = tokens::colour;
} // namespace

IconButton::IconButton (const juce::String& name, Icon i) : juce::Button (name), icon (i)
{
    setHasFocusOutline (true);
    setMouseClickGrabsKeyboardFocus (false);
}

float IconButton::getIconSide() const
{
    return iconSize > 0.0f ? iconSize : static_cast<float> (std::min (getWidth(), getHeight())) * 2.0f / 3.0f;
}

void IconButton::setLitColour (juce::Colour colour)
{
    litColour = colour;
    repaint();
}

void IconButton::setRestColour (juce::Colour colour)
{
    restColour = colour;
    repaint();
}

void IconButton::setIconSize (float size)
{
    iconSize = size;
    repaint();
}

void IconButton::setIconRotation (float radians)
{
    iconRotation = radians;
    repaint();
}

void IconButton::setOffLook (bool o)
{
    offLook = o;
    repaint();
}

void IconButton::setMomentary (bool m)
{
    momentary = m;
    if (momentary)
        setClickingTogglesState (false);
}

bool IconButton::isLit() const { return momentary ? held : (getToggleState() && ! offLook); }

bool IconButton::isOff() const { return offLook && getToggleState(); }

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const float alpha = enabledAlpha (*this);
    const float side = static_cast<float> (std::min (getWidth(), getHeight()));
    const auto square = getLocalBounds().toFloat().withSizeKeepingCentre (side, side);
    // The icon's 16 px grid in a 24 px button, in proportion at other sizes.
    const float iconSide = getIconSide();
    const auto iconArea = square.withSizeKeepingCentre (iconSide, iconSide);

    juce::Colour ink;
    const bool localPower = icon == Icon::power && ! isColourSpecified (juce::TextButton::textColourOnId);
    if (isOff())
    {
        const auto tint = localPower ? colour::fill1 : findColour (juce::TextButton::buttonOnColourId);
        g.setColour (lit (tint, highlighted, down).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (square, tokens::size::r2);
        ink = lit (localPower ? colour::text3 : findColour (juce::TextButton::textColourOnId), highlighted, down);
    }
    else if (localPower && (offLook || isLit()))
        ink = lit (staple::LookAndFeel::accent (*this, colour::curveMain), highlighted, down);
    else if (isLit())
        ink = lit (litColour == colour::curveMain ? staple::LookAndFeel::accent (*this, litColour) : litColour, highlighted, down);
    else
        ink = highlighted || down ? colour::text1 : restColour;
    const juce::Graphics::ScopedSaveState saved (g);
    if (iconRotation != 0.0f)
        g.addTransform (juce::AffineTransform::rotation (iconRotation, iconArea.getCentreX(), iconArea.getCentreY()));
    drawIcon (g, icon, iconArea, ink.withMultipliedAlpha (alpha));
}

// An audition belongs to the input that started it. JUCE's ordinary click
// feedback can release Space on hover or flash buttonDown again on mouse-up.
void IconButton::mouseEnter (const juce::MouseEvent& e)
{
    if (! auditionVisibility || ! isDown()) juce::Button::mouseEnter (e);
}

void IconButton::mouseExit (const juce::MouseEvent& e)
{
    if (! auditionVisibility || ! isDown()) juce::Button::mouseExit (e);
}

void IconButton::mouseDown (const juce::MouseEvent& e)
{
    if (auditionVisibility)
    {
        if (! spaceHeld && isEnabled() && isShowing() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
            setState (buttonDown);
        return;
    }
    if (hold.begin (*this, e)) return;
    juce::Button::mouseDown (e);
    if (momentary && isEnabled() && e.mods.isLeftButtonDown())
        setHeld (true);
}

void IconButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! auditionVisibility && ! hold.held)
        juce::Button::mouseDrag (e);
}

void IconButton::mouseUp (const juce::MouseEvent& e)
{
    if (auditionVisibility)
    {
        if (! spaceHeld && isDown()) setState (isMouseOver() ? buttonOver : buttonNormal);
        return;
    }
    if (hold.finish (*this, e)) return;
    juce::Button::mouseUp (e);
    setHeld (false);
}

// Hiding a drawer, editor or Gallery page need not hide the button itself.
// Watch the ancestor chain only for controls that can own an audition.
struct IconButton::AuditionVisibility final : juce::ComponentMovementWatcher
{
    explicit AuditionVisibility (IconButton& b) : ComponentMovementWatcher (&b), button (b) {}
    void componentMovedOrResized (bool, bool) override {}
    void componentPeerChanged() override { button.cancelAudition(); }
    void componentVisibilityChanged() override
    {
        if (! button.isShowing()) button.cancelAudition();
    }
    IconButton& button;
};

void IconButton::setSpaceHoldEnabled (bool enabled)
{
    if (enabled == (auditionVisibility != nullptr)) return;
    if (enabled)
    {
        auditionVisibility = std::make_unique<AuditionVisibility> (*this);
        setWantsKeyboardFocus (true);
    }
    else
    {
        cancelAudition();
        auditionVisibility.reset();
    }
}

bool IconButton::keyPressed (const juce::KeyPress& key)
{
    if (! auditionVisibility) return juce::Button::keyPressed (key);
    if (key != juce::KeyPress::spaceKey || ! isEnabled() || ! isShowing())
        return false;
    if (! spaceHeld && ! isDown())
    {
        spaceHeld = true;
        setState (buttonDown);
    }
    return true;
}

bool IconButton::keyStateChanged (bool down)
{
    if (! spaceHeld || down || juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey))
        return false;
    cancelAudition();
    return true;
}

void IconButton::cancelAudition()
{
    spaceHeld = false;
    if (isDown()) setState (buttonNormal);
}

// Button::updateState infers a fresh press from any held mouse button.
// A cancelled audition must stay off until another deliberate press.
void IconButton::focusGained (FocusChangeType cause)
{
    if (auditionVisibility) repaint();
    else juce::Button::focusGained (cause);
}

void IconButton::focusLost (FocusChangeType cause)
{
    if (! auditionVisibility) return juce::Button::focusLost (cause);
    cancelAudition();
    repaint();
}

void IconButton::visibilityChanged()
{
    if (! auditionVisibility) return juce::Button::visibilityChanged();
    if (! isShowing()) cancelAudition();
}

void IconButton::enablementChanged()
{
    if (! auditionVisibility)
    {
        if (! isEnabled()) setHeld (false);
        return juce::Button::enablementChanged();
    }
    if (! isEnabled()) cancelAudition();
    repaint();
}

void IconButton::setHeld (bool nowHeld)
{
    if (nowHeld == held)
        return;
    held = nowHeld;
    repaint();
    if (held && onPress != nullptr)
        onPress();
    else if (! held && onRelease != nullptr)
        onRelease();
}

} // namespace staple
