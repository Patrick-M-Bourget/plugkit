// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at dbb1127): its OutputReadout's look and behaviour, as
// FooterReadout's; listed in eq1#231. Its drag, keys and double-click are eq1's OutputReadout's at eq1 df4ea6f
// (eq1#242), behind makeDraggable.

#include "FooterReadout.h"
#include "staple/Help.h"

#include "staple/LookAndFeel.h"
#include "staple/Tokens.h"
#include "staple/controls/Knob.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
} // namespace

FooterReadout::FooterReadout (const juce::String& title, const juce::String& l, const juce::String& tooltip)
    : staple::TextChip ({}, Look::plain), label (l)
{
    setName (title);
    setTitle (title);
    setTextIsValue (true);
    setTooltip (tooltip);
    staple::setHelp (*this, staple::helpLineOf (tooltip), title);
    setInk (colour::text1);
}

void FooterReadout::setNotApplied (bool n)
{
    notApplied = n;
    setInk (n ? colour::text4 : colour::text1);
}

void FooterReadout::setOpen (bool o)
{
    open = o;
    repaint();
}

void FooterReadout::makeDraggable (const juce::String& settingName, const juce::String& tooltip)
{
    draggable = true;
    slider.setName (settingName);
    slider.setTitle (settingName);
    setTooltip (tooltip);
    staple::setHelp (*this, staple::helpLineOf (tooltip), getTitle());
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

double FooterReadout::Setting::valueDraggedBy (double from, float pixels, bool fine)
{
    return staple::draggedAlongRange (*this, from, pixels, fine);
}

void FooterReadout::mouseDown (const juce::MouseEvent& e)
{
    staple::TextChip::mouseDown (e);
    if (! draggable || ! isEnabled() || ! e.mods.isLeftButtonDown())
        return;
    if (e.getNumberOfClicks() == 1)
    {
        openBeforeClick = open;
        return;
    }

    // Keep single clicks immediate. A second press is a reset, so undo just
    // the panel toggle from the first click before the reset-and-drag begins.
    const auto before = std::exchange (openBeforeClick, std::nullopt);
    if (before && *before != open && onClick != nullptr)
        onClick();
    slider.startMouseDrag (e);
}

void FooterReadout::mouseDrag (const juce::MouseEvent& e)
{
    staple::TextChip::mouseDrag (e);
    if (! draggable || ! isEnabled() || ! e.mods.isLeftButtonDown() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    // A drag counts from the press, once it has moved far enough not to be a click.
    if (! slider.isMouseDragging())
        slider.startMouseDrag (e.withNewPosition (e.mouseDownPosition));
    slider.continueMouseDrag (e);
}

void FooterReadout::mouseUp (const juce::MouseEvent& e)
{
    if (draggable)
    {
        slider.endMouseDrag();
        // Don't let release after a drag or reset toggle the panel again.
        if (e.mouseWasDraggedSinceMouseDown() || e.getNumberOfClicks() >= 2)
            setState (buttonNormal);
    }
    staple::TextChip::mouseUp (e);
}

void FooterReadout::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! draggable || ! isEnabled() || ! slider.applyWheelStep (e, wheel))
        juce::Component::mouseWheelMove (e, wheel);
}

bool FooterReadout::keyPressed (const juce::KeyPress& key)
{
    if (draggable && isEnabled() && slider.keyPressed (key))
    {
        staple::LookAndFeel::keyUsed (*this);
        return true;
    }
    return staple::TextChip::keyPressed (key);
}

bool FooterReadout::keyStateChanged (bool isKeyDown)
{
    if (draggable)
        slider.keyStateChanged (isKeyDown);
    return staple::TextChip::keyStateChanged (isKeyDown);
}

void FooterReadout::focusLost (FocusChangeType cause)
{
    if (draggable)
        slider.focusLost (cause);
    staple::TextChip::focusLost (cause);
}

void FooterReadout::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    if (open)
    {
        const auto tint = staple::LookAndFeel::accent (*this, colour::fill2);
        g.setColour (tint.withAlpha (colour::fill2.getFloatAlpha()));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), staple::tokens::size::r2);
    }
    staple::TextChip::paintButton (g, highlighted && ! open, down && ! open);
}

} // namespace plugkit::ui
