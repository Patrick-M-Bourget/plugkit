// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at dbb1127): its OutputReadout's look and behaviour, as
// FooterReadout's; listed in eq1#231. Its drag, keys and double-click are eq1's OutputReadout's at eq1 df4ea6f
// (eq1#242), behind makeDraggable.

#include "FooterReadout.h"
#include "ValueText.h"
#include "staple/Fonts.h"
#include "staple/Light.h"
#include "staple/Help.h"

#include "staple/LookAndFeel.h"
#include "staple/Tokens.h"
#include "staple/controls/Knob.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;
constexpr int gainScaleWidth = 54, readoutPadding = 10, gainScaleGap = staple::tokens::footer::labelGap;

juce::Font readoutFont() { return staple::font (size::fs3); }
} // namespace

GainScaleReadout::GainScaleReadout() : KeyboardSlider ("Gain Scale")
{
    setSliderStyle (juce::Slider::LinearBarVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setArrowSteps (5.0, 1.0);
    setDoubleClickReturnValue (true, 100.0);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    staple::setHelp (*this, "Scales every Band's Gain and Dynamic Range. Cut filters still apply at 0%. Drag vertically or double-click for 100%.");
}

void GainScaleReadout::setNotApplied (bool n)
{
    notApplied = n;
    repaint();
}

juce::String GainScaleReadout::text() const { return valueText::percent (getValue()); }

void GainScaleReadout::paint (juce::Graphics& g)
{
    staple::paintSelectorSurface (g, *this, getLocalBounds().toFloat(), isMouseOverOrDragging(), isMouseButtonDown());
    auto area = getLocalBounds().reduced (readoutPadding, 0);
    g.setFont (readoutFont());
    g.setColour (colour::text2.withMultipliedAlpha (staple::enabledAlpha (*this)));
    g.drawText (getName(), area.removeFromLeft (staple::textWidth (readoutFont(), getName())), juce::Justification::centredLeft, false);
    area.removeFromLeft (gainScaleGap);
    g.setColour ((notApplied ? colour::text4 : colour::text1).withMultipliedAlpha (staple::enabledAlpha (*this)));
    g.setFont (staple::font (size::fs3, staple::Weight::medium));
    g.drawText (text(), area, juce::Justification::centredLeft, false);
}

void GainScaleReadout::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
}

void GainScaleReadout::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void GainScaleReadout::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
}

double GainScaleReadout::valueDraggedBy (double from, float pixels, bool fine)
{
    return juce::jlimit (getMinimum(), getMaximum(), static_cast<double> (juce::roundToInt (from + pixels * (fine ? 0.25 : 1.0))));
}

int GainScaleReadout::getIdealWidth() const
{
    return staple::textWidth (readoutFont(), getName()) + gainScaleGap
           + std::max (gainScaleWidth, staple::textWidth (readoutFont(), "200%") + 2 * readoutPadding);
}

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
    setChevron (footerChevron (8.0f, open));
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
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown())
    {
        openBeforeClick.reset();
        return;
    }
    staple::TextChip::mouseDown (e);
    if (! draggable || ! isEnabled() || ! slider.isEnabled() || ! e.mods.isLeftButtonDown())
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
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    staple::TextChip::mouseDrag (e);
    if (! draggable || ! isEnabled() || ! slider.isEnabled() || ! e.mods.isLeftButtonDown() || ! e.mouseWasDraggedSinceMouseDown())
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
