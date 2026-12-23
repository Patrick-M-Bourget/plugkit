// Copied from eq1's plugin/staple/controls/IconButton.cpp (eq1 at dbb1127); listed in eq1#231.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "IconButton.h"

#include "../Light.h"

#include <utility>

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
    if (hold.enabled && (spaceHeld || hold.held || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu())) return;
    if (hold.begin (*this, e)) return;
    juce::Button::mouseDown (e);
    if (momentary && isEnabled() && e.mods.isLeftButtonDown())
        setHeld (true);
}

void IconButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! auditionVisibility && ! hold.held && ! spaceHeld)
        juce::Button::mouseDrag (e);
}

void IconButton::mouseUp (const juce::MouseEvent& e)
{
    if (auditionVisibility)
    {
        if (! spaceHeld && isDown()) setState (isMouseOver() ? buttonOver : buttonNormal);
        return;
    }
    if (hold.enabled && spaceHeld) return;
    if (hold.finish (*this, e)) return;
    // After cancellation, JUCE may still deliver the original mouse-up.
    // Only an already latched toggle uses the normal click-to-release path.
    if (hold.enabled && ! getToggleState()) return;
    juce::Button::mouseUp (e);
    setHeld (false);
}

// Hiding a drawer, editor or Gallery page need not hide the button itself.
// Watch the ancestor chain only for controls that can own a temporary press.
struct IconButton::HoldVisibility final : juce::ComponentMovementWatcher
{
    explicit HoldVisibility (IconButton& b) : ComponentMovementWatcher (&b), button (b) {}
    void componentMovedOrResized (bool, bool) override {}
    void componentPeerChanged() override { button.cancelPress(); }
    void componentVisibilityChanged() override
    {
        if (! button.isShowing()) button.cancelPress();
    }
    IconButton& button;
};

void IconButton::setMomentaryHold (bool enabled)
{
    if (enabled == hold.enabled) return;
    if (! enabled) cancelMomentaryHold();
    hold.enabled = enabled;
    holdVisibility = enabled ? std::make_unique<HoldVisibility> (*this) : nullptr;
    setMouseClickGrabsKeyboardFocus (enabled);
}

void IconButton::cancelMomentaryHold()
{
    if (! hold.enabled) return;
    spaceHeld = false;
    const bool temporary = std::exchange (hold.held, false);
    if (isDown()) setState (buttonNormal);
    if (temporary) setToggleState (false, juce::sendNotification);
}

void IconButton::setSpaceHoldEnabled (bool enabled)
{
    if (enabled == (auditionVisibility != nullptr)) return;
    if (enabled)
    {
        auditionVisibility = std::make_unique<HoldVisibility> (*this);
        setWantsKeyboardFocus (true);
    }
    else
    {
        cancelPress();
        auditionVisibility.reset();
    }
}

bool IconButton::keyPressed (const juce::KeyPress& key)
{
    if (hold.enabled && key == juce::KeyPress::spaceKey && isEnabled() && isShowing())
    {
        // Space repeats must not restart the clock or release a new latch.
        if (! spaceHeld && ! hold.held && ! isDown())
        {
            spaceHeld = true;
            spacePressedAt = juce::Time::getMillisecondCounter();
            hold.held = ! getToggleState();
            setState (buttonDown);
            setToggleState (hold.held, juce::sendNotification);
        }
        return true;
    }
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
    if (hold.enabled && juce::Time::getMillisecondCounter() - spacePressedAt < tokens::controls::momentaryHoldMs)
        hold.held = false; // A deliberate tap leaves Freeze latched.
    cancelPress();
    return true;
}

void IconButton::cancelPress()
{
    if (hold.enabled) return cancelMomentaryHold();
    spaceHeld = false;
    if (isDown()) setState (buttonNormal);
}

// Button::updateState infers a fresh press from any held mouse button.
// A cancelled audition must stay off until another deliberate press.
void IconButton::focusGained (FocusChangeType cause)
{
    if (auditionVisibility || hold.enabled) repaint();
    else juce::Button::focusGained (cause);
}

void IconButton::focusLost (FocusChangeType cause)
{
    if (! auditionVisibility && ! hold.enabled) return juce::Button::focusLost (cause);
    cancelPress();
    repaint();
}

void IconButton::visibilityChanged()
{
    if (! auditionVisibility && ! hold.enabled) return juce::Button::visibilityChanged();
    if (! isShowing()) cancelPress();
}

void IconButton::enablementChanged()
{
    if (! auditionVisibility && ! hold.enabled)
    {
        if (! isEnabled()) setHeld (false);
        return juce::Button::enablementChanged();
    }
    if (! isEnabled()) cancelPress();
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
