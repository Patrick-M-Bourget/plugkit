// Copied from eq1's plugin/HoverCard.cpp (eq1 at d715e43), over BandEditing and EqHost; listed in eq1#231.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/eq/HoverCard.h"

#include "plugkit/ui/eq/BandMenu.h"
#include "plugkit/ui/eq/ShapeIcon.h"
#include "plugkit/ui/ShowMenu.h"
#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Light.h"
#include "plugkit/ui/staple/Painting.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/TypeIn.h"

#include <algorithm>

namespace plugkit::ui::eq
{

namespace
{
namespace tokens = staple::tokens;
namespace colour = tokens::colour;
namespace card = tokens::bandHoverCard;

// The columns, inside the padding (eq1's HANDOFF.md, "HoverCard"): Bypass over the Shape, the values, Delete over ▾.
constexpr int button = 22, leftColumn = 26, rightColumn = button, valuesWidth = 84, valueHeight = 18;
constexpr int columnGap = (card::width - 2 * card::padding - leftColumn - valuesWidth - rightColumn) / 2;
constexpr int shapeWidth = 26, shapeHeight = 20;
// The strip: each Shape 32 x 28 px, 1 px apart, inside a 1 px border and 3 px of padding.
constexpr int optionWidth = 32, optionHeight = 28, optionGap = 1, stripInset = 4, stripGap = 6;

// The x that keeps something width wide, wanted at x, 6 px inside the display's left and right.
int insideDisplay (juce::Rectangle<int> display, int width, int x)
{
    return juce::jlimit (display.getX() + card::inset, std::max (display.getX() + card::inset, display.getRight() - card::inset - width), x);
}
} // namespace

//==============================================================================
class HoverCard::ShapeChoice final : public juce::Button
{
public:
    explicit ShapeChoice (const juce::String& name) : juce::Button (name)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    Shape shown = Shape::Bell;
    juce::Colour iconColour = colour::text2;
    bool marked = false; // the strip's Shape now, or the card's Shape while its strip is open

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto area = getLocalBounds().toFloat();
        if (marked || highlighted || down)
        {
            g.setColour (staple::lit (marked ? colour::fill2 : colour::fill1, highlighted, down));
            g.fillRoundedRectangle (area, tokens::size::r1);
        }
        staple::drawIcon (g, shapeIcon (shown), juce::Rectangle<float> (20.0f, 12.0f).withCentre (area.getCentre()), iconColour);
    }
};

//==============================================================================
HoverCard::Value::Value (Kind k) : kind (k)
{
    setSliderStyle (juce::Slider::LinearBarVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

HoverCard::Value::~Value() { stop(); }

juce::String HoverCard::Value::text()
{
    if (! isEnabled() && readOnlyText.isNotEmpty())
        return readOnlyText;
    if (parameterText)
        return parameterText (getValue());
    const double value = getValue();
    switch (kind)
    {
        case Kind::frequency:
            return valueText::frequency (value, { .belowHundredHz = 1, .hz = 0, .kHz = 2, .fromTenKHz = 2 });
        case Kind::gain:
            return valueText::signedDb (value, { .decimals = 2 });
        case Kind::slope:
            return slopeText (value, false);
        case Kind::q:
            return "Q " + valueText::q (value, value < 1.0 ? 3 : 2);
    }
    return {};
}

void HoverCard::Value::stop()
{
    if (isMouseDragging())
        endMouseDrag();
    closeField (false);
}

void HoverCard::Value::paint (juce::Graphics& g)
{
    if (isTypingIn())
        return;
    const auto area = getLocalBounds().toFloat();
    if (isMouseDragging())
    {
        g.setColour (colour::fill2);
        g.fillRoundedRectangle (area, tokens::size::r1);
    }
    g.setFont (staple::font (tokens::size::fs3, kind == Kind::frequency ? staple::Weight::semiBold : staple::Weight::regular));
    g.setColour (! isEnabled() && getAlpha() == 1.0f ? colour::text3 : kind == Kind::q ? colour::text2 : colour::text1);
    g.drawText (text(), area.withTrimmedLeft (4.0f), juce::Justification::centredLeft, false);
}

void HoverCard::Value::resized()
{
    if (field != nullptr)
        field->setBounds (getLocalBounds());
}

void HoverCard::Value::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && ! isTypingIn())
        startMouseDrag (e);
    repaint();
}

void HoverCard::Value::mouseDrag (const juce::MouseEvent& e)
{
    if (isMouseDragging())
        continueMouseDrag (e);
}

void HoverCard::Value::mouseUp (const juce::MouseEvent&)
{
    if (isMouseDragging())
        endMouseDrag();
    repaint();
}

void HoverCard::Value::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! isEnabled() || isTypingIn())
        return;
    if (isMouseDragging())
        endMouseDrag();
    field = staple::makeTypeInField (getTitle() + " value", textToType (getTextFromValue (getValue())), [this] { closeField (true); },
                                     [this] { closeField (false); });
    addAndMakeVisible (*field);
    resized();
    repaint();
    staple::focusTypeInField (*field);
}

void HoverCard::Value::closeField (bool commit)
{
    if (field == nullptr)
        return;
    const auto typed = staple::closeTypeInField (field);
    if (commit)
        commitTypedText (typed);
    repaint();
}

void HoverCard::Value::enablementChanged()
{
    if (! isEnabled()) stop();
    setMouseCursor (isEnabled() ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

double HoverCard::Value::valueDraggedBy (double from, float pixels, bool fine) { return staple::draggedAlongRange (*this, from, pixels, fine); }

//==============================================================================
HoverCard::HoverCard (EqHost& h, BandEditing& e) : host (h), editing (e)
{
    setWantsKeyboardFocus (false);
    bypass.setOffLook (true);
    bypass.setRestColour (colour::text2);
    bypass.setIconSize (13.0f);
    bypass.onClick = [this] {
        if (slot != 0)
            editing.setBypass ({ slot }, ! editing.band (slot).eq.bypass);
        refresh();
    };
    deleteButton.setIconSize (10.0f);
    deleteButton.onClick = [this] {
        if (slot == 0 || ! editing.canDelete (slot))
            return;
        editing.deleteBand (slot);
        hide();
    };
    more.setIconSize (10.0f);
    more.setRestColour (colour::text2);
    more.onClick = [this] { openMenu(); };
    for (auto* b : { &bypass, &deleteButton, &more })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }

    shape = std::make_unique<ShapeChoice> ("Hover Card Shape");
    shape->onClick = [this] {
        if (shapeStrip() != nullptr)
            closeStrip();
        else if (slot != 0 && editing.canChangeShape (slot))
            openStrip();
    };
    addAndMakeVisible (*shape);

    frequency = std::make_unique<Value> (Value::Kind::frequency);
    gain = std::make_unique<Value> (Value::Kind::gain);
    q = std::make_unique<Value> (Value::Kind::q);
    slope = std::make_unique<Value> (Value::Kind::slope);
    for (auto* value : values())
    {
        value->onValueChange = [value] { value->repaint(); };
        addAndMakeVisible (*value);
    }
    fade.apply = [this] (float alpha) {
        for (auto* value : values())
            value->setAlpha (alpha);
    };

    // What it and each control do, for the help strip under the footer.
    staple::setHelp (*this, "Quick controls for this Band, which edit it without selecting it", "Hover Card");
    staple::setHelp (bypass, "Turns the Band off, keeping its settings", "Bypass");
    staple::setHelp (*shape, "The kind of filter the Band applies; click for the others", "Shape");
    staple::setHelp (*slope, "Drag to adjust the slope or double-click to type dB per octave.", "Slope");
    staple::setHelp (*q, "How sharply the curve bends around Frequency; drag, or double-click to type", "Q");
    staple::setHelp (deleteButton, "Removes the Band; its slot keeps the settings", "Delete");
    staple::setHelp (more, "Open the menu for this band alone to clear dynamics, split, copy or paste.", "Band menu");

    // Its controls report entering and leaving it.
    addMouseListener (this, true);
}

HoverCard::~HoverCard()
{
    removeMouseListener (this);
    if (strip != nullptr)
        strip->removeMouseListener (this);
    for (auto* value : values())
        value->stop();
    frequencyAttachment.reset();
    gainAttachment.reset();
    qAttachment.reset();
    slopeAttachment.reset();
}

bool HoverCard::isFrozen() const
{
    const auto all = values();
    return std::any_of (all.begin(), all.end(), [] (const Value* value) { return value->isBusy(); });
}

bool HoverCard::isHeld() const { return menuOpen || shapeStrip() != nullptr || isFrozen(); }

juce::Colour HoverCard::bandColour() const { return eq::bandColour (std::max (1, slot)); }

void HoverCard::openStrip()
{
    auto* layer = getParentComponent();
    if (slot == 0 || layer == nullptr)
        return;
    if (strip == nullptr)
    {
        struct Strip final : juce::Component
        {
            juce::OwnedArray<ShapeChoice> options;
            void paint (juce::Graphics& g) override
            {
                const auto area = getLocalBounds().toFloat();
                g.setColour (colour::menu);
                g.fillRoundedRectangle (area, tokens::size::r3);
                g.setColour (colour::line2);
                g.drawRoundedRectangle (area.reduced (0.5f), tokens::size::r3, 1.0f);
            }
        };
        auto made = std::make_unique<Strip>();
        made->setTitle ("Shape");
        staple::setHelp (*made, "Picks the Band's Shape", "Shape");
        made->setWantsKeyboardFocus (false);
        for (int i = 0; i < shapeNames().size(); ++i)
        {
            auto option = std::make_unique<ShapeChoice> (shapeNames()[i]);
            option->setTitle (shapeNames()[i]);
            option->shown = static_cast<Shape> (i);
            option->setBounds (stripInset + i * (optionWidth + optionGap), stripInset, optionWidth, optionHeight);
            option->onClick = [this, picked = option->shown] {
                if (slot != 0)
                    editing.setShape (slot, picked);
                closeStrip();
                refresh();
            };
            made->addAndMakeVisible (*made->options.add (option.release()));
        }
        strip = std::move (made);
        strip->setSize (2 * stripInset + shapeNames().size() * (optionWidth + optionGap) - optionGap, 2 * stripInset + optionHeight);
        strip->addMouseListener (this, true);
    }
    layer->addAndMakeVisible (*strip);
    strip->toFront (false);
    const auto current = editing.band (slot).eq.shape;
    for (auto* child : strip->getChildren())
        if (auto* option = dynamic_cast<ShapeChoice*> (child))
        {
            option->marked = option->shown == current;
            option->iconColour = option->marked ? bandColour() : colour::text2;
            option->repaint();
        }
    placeStrip();
    shape->marked = true;
    shape->repaint();
}

void HoverCard::closeStrip()
{
    if (strip == nullptr)
        return;
    strip->setVisible (false);
    shape->marked = false;
    shape->repaint();
}

void HoverCard::placeStrip()
{
    if (shapeStrip() == nullptr)
        return;
    const auto cardArea = body();
    const int width = strip->getWidth(), height = strip->getHeight();
    const int x = insideDisplay (within, width, cardArea.getX());
    const bool room = cardArea.getBottom() + stripGap + height <= within.getBottom() - card::inset;
    strip->setTopLeftPosition (x, room ? cardArea.getBottom() + stripGap : cardArea.getY() - stripGap - height);
}

void HoverCard::show (int newSlot, juce::Point<float> handle, juce::Rectangle<int> display)
{
    within = display;
    const bool changed = newSlot != slot;
    if (changed)
        attach (newSlot);
    else if (isFrozen())
    {
        // It stays where it opened while a value is dragged or typed in.
        refresh();
        return;
    }
    const auto x = juce::roundToInt (handle.x), y = juce::roundToInt (handle.y);
    refresh();
    const bool fixed = fixedTitle.isNotEmpty();
    const int width = fixed ? 132 : card::width;
    const int rows = (fixed ? 1 : 0) + 1 + int (gain->isVisible()) + int (slope->isVisible()) + int (q->isVisible());
    const int height = std::max (fixed ? 0 : card::height, 2 * card::padding + valueHeight * rows);
    const int top = within.getY() + card::inset;
    const int bottom = std::max (top, within.getBottom() - card::inset - height);
    const bool oldAbove = above;
    above = y - within.getY() > std::max (card::roomAbove, height + card::gap + card::inset)
         || (y + card::gap > bottom && y > within.getCentreY());
    auto area = juce::Rectangle<int> (width, height).withCentre ({ x, 0 });
    area.setY (std::clamp (above ? y - card::gap - height : y + card::gap, top, bottom));
    area.setX (insideDisplay (within, width, area.getX()));
    const float newTipX = static_cast<float> (margin + std::clamp (x - area.getX(), card::padding, width - card::padding));
    setBounds (area.expanded (margin));
    placeStrip();
    if (oldAbove != above || ! juce::approximatelyEqual (newTipX, tipX))
    {
        tipX = newTipX;
        repaint();
    }
    setVisible (true);
    if (changed) toFront (false);
}

void HoverCard::hide()
{
    attach (0);
    closeStrip();
    pointerOver = false;
    setVisible (false);
}

void HoverCard::attach (int newSlot)
{
    for (auto* value : values())
        value->stop();
    // The old attachments go first, so they let go of the values.
    frequencyAttachment.reset();
    gainAttachment.reset();
    qAttachment.reset();
    slopeAttachment.reset();
    pointerOver = false;
    fixedTitle.clear();
    slot = newSlot;
    if (slot == 0)
        return;

    const bool fixed = editing.parameters().isFixed (slot);
    if (fixed)
    {
        fixedTitle = editing.parameters().fixedName (slot);
        if (fixedTitle.isEmpty())
            if (auto* cutoff = editing.parameters().find (slot, field::frequency))
                fixedTitle = cutoff->getName (32);
    }
    bypass.setVisible (! fixed);
    shape->setVisible (! fixed);
    deleteButton.setVisible (! fixed);
    more.setVisible (! fixed);
    staple::setHelp (*frequency, "Drag to adjust frequency or double-click to type a value.", "Frequency");
    staple::setHelp (*gain, "Drag to adjust gain or double-click to type a value.", "Gain");
    auto& state = editing.parameters().state();
    const std::pair<Value*, const char*> attached[] = { { frequency.get(), field::frequency }, { gain.get(), field::gain }, { q.get(), field::q },
                                                       { slope.get(), field::slope } };
    std::unique_ptr<SliderAttachment>* attachments[] = { &frequencyAttachment, &gainAttachment, &qAttachment, &slopeAttachment };
    for (size_t i = 0; i < std::size (attached); ++i)
    {
        const auto& [value, name] = attached[i];
        value->readOnlyText.clear();
        value->hasParameter = false;
        value->parameterText = i == 1 ? editing.parameters().gainMapping (slot).format : nullptr;
        value->setTitle ("Band " + juce::String (slot) + " " + (i == 0 ? "Frequency" : i == 1 ? "Gain" : i == 2 ? "Q" : "Slope"));
        if (auto* parameter = editing.parameters().find (slot, name))
        {
            *attachments[i] = std::make_unique<SliderAttachment> (state, parameter->getParameterID(), *value);
            // No reset gesture: a double-click types a value.
            value->setDoubleClickReturnValue (false, 0.0);
            value->describe (*parameter);
            if (fixed && i == 0)
                value->parameterText = [parameter] (double hz) {
                    if (parameter->getCurrentValueAsText() == "Off") return juce::String ("Off");
                    return valueText::frequency (hz, { .belowHundredHz = 1, .hz = 0, .kHz = 2, .fromTenKHz = 2 });
                };
            if (value->parameterText)
            {
                value->setTitle (parameter->getName (64));
                staple::setHelp (*value, "Drag to adjust or double-click to type a value.", parameter->getName (64));
            }
            value->hasParameter = true;
        }
    }

    const auto band = "Band " + juce::String (slot);
    setTitle ((fixed ? fixedTitle : band) + " quick controls");
    bypass.setTitle (band + " Bypass");
    deleteButton.setTitle ("Delete " + band);
    more.setTitle (band + " menu");
    shape->setTitle (band + " Shape");
    closeStrip();
    fade.jump (editing.band (slot).eq.bypass ? tokens::motion::bypassedAlpha : 1.0f);
    repaint();
}

void HoverCard::refresh()
{
    if (slot == 0)
        return;
    const auto band = editing.band (slot).eq;
    bypass.setToggleState (band.bypass, juce::dontSendNotification);
    bypass.setEnabled (editing.parameters().find (slot, field::bypass) != nullptr);
    deleteButton.setEnabled (editing.canDelete (slot));
    if (band.bypass && strip != nullptr && strip->isVisible()) closeStrip();
    shape->setEnabled (! band.bypass && editing.canChangeShape (slot));
    frequency->setEnabled (! band.bypass && frequency->hasParameter);
    if (shape->shown != band.shape || shape->iconColour != bandColour())
    {
        shape->shown = band.shape;
        shape->iconColour = bandColour();
        shape->repaint();
    }
    // A value with no parameter shows the Band's own, read-only.
    if (! frequency->hasParameter)
    {
        frequency->setEnabled (false);
        frequency->readOnlyText = valueText::frequency (band.frequency, { .belowHundredHz = 1, .hz = 0, .kHz = 2, .fromTenKHz = 2 });
    }
    // Show each editable field once. A shelf has both gain and slope,
    // whereas a cut only has slope. Fixed nodes have their own mapped units.
    const bool hasLevel = gain->hasParameter && (hasGain (band.shape) || gain->parameterText);
    const bool hasQ = q->hasParameter && band.shape != Shape::FlatTilt;
    const bool hasRate = slope->hasParameter && hasSlope (band.shape);
    const bool layoutChanged = gain->isVisible() != hasLevel || q->isVisible() != hasQ || slope->isVisible() != hasRate;
    gain->setVisible (hasLevel);
    gain->setEnabled (! band.bypass && hasLevel);
    if (! hasLevel)
        gain->readOnlyText = isCut (band.shape) ? slopeText (band.slope, band.brickwall) : "No Gain";
    else
        gain->readOnlyText.clear();
    q->setVisible (hasQ);
    q->setEnabled (! band.bypass && hasQ);
    slope->setVisible (hasRate);
    const bool brickwall = isCut (band.shape) && band.brickwall;
    slope->setEnabled (! band.bypass && hasRate && ! brickwall);
    if (hasRate && ! slope->isEnabled())
    {
        const auto text = slopeText (band.slope, brickwall);
        if (text != slope->readOnlyText)
        {
            slope->readOnlyText = text;
            slope->repaint();
        }
    }
    // Changing shape can exchange two rows without changing the card height.
    if (layoutChanged) resized();
    fade.towards (band.bypass ? tokens::motion::bypassedAlpha : 1.0f);
}

juce::PopupMenu HoverCard::menu()
{
    const juce::Component::SafePointer<HoverCard> safe (this);
    const int shown = slot;
    const BandMenu bandMenu { editing,
                              { shown },
                              host.isStereoPlacementAvailable(),
                              [safe, shown] {
                                  if (safe != nullptr)
                                  {
                                      safe->editing.deleteBand (shown);
                                      safe->hide();
                                  }
                              },
                              {},
                              [] (std::vector<int>) {},
                              juce::SystemClipboard::getTextFromClipboard(),
                              [] (const juce::String& text) { juce::SystemClipboard::copyTextToClipboard (text); },
                              host.clipboardFormat() };
    return bandMenu.build();
}

void HoverCard::openMenu()
{
    if (slot == 0)
        return;
    menuOpen = true;
    const juce::Component::SafePointer<HoverCard> safe (this);
    showMenu (menu(), *this, juce::PopupMenu::Options().withTargetComponent (&more), [safe] (int) {
        if (safe != nullptr)
            safe->menuOpen = false;
    });
}

void HoverCard::resized()
{
    auto area = bodyArea().reduced (card::padding);
    if (fixedTitle.isNotEmpty())
    {
        area.removeFromTop (valueHeight);
        for (auto* value : values())
            if (value->isVisible()) value->setBounds (area.removeFromTop (valueHeight));
        return;
    }
    auto left = area.removeFromLeft (leftColumn);
    auto right = area.removeFromRight (rightColumn);
    bypass.setBounds (left.removeFromTop (button).withSizeKeepingCentre (button, button));
    shape->setBounds (left.removeFromBottom (shapeHeight).withSizeKeepingCentre (shapeWidth, shapeHeight));
    deleteButton.setBounds (right.removeFromTop (button));
    more.setBounds (right.removeFromBottom (button));
    auto middle = area.withTrimmedLeft (columnGap).withWidth (valuesWidth);
    for (auto* value : { frequency.get(), gain.get(), slope.get(), q.get() })
        if (value->isVisible()) value->setBounds (middle.removeFromTop (valueHeight));
}

void HoverCard::paint (juce::Graphics& g)
{
    const auto body = bodyArea().toFloat();
    staple::drawSoftShadow (g, body, tokens::size::r3, tokens::shadow::shadow1);
    const auto border = staple::LookAndFeel::themed (*this, staple::LookAndFeel::accentId, colour::hoverCardLine)
                            .withAlpha (colour::hoverCardLine.getFloatAlpha());
    g.setColour (staple::LookAndFeel::surface (*this, colour::menu));
    g.fillRoundedRectangle (body, tokens::size::r3);
    g.setColour (border);
    g.drawRoundedRectangle (body.reduced (0.5f), tokens::size::r3, 1.0f);

    if (fixedTitle.isNotEmpty())
    {
        g.setColour (colour::text2);
        g.setFont (staple::labelFont());
        g.drawText (fixedTitle, bodyArea().reduced (card::padding).removeFromTop (valueHeight).withTrimmedLeft (4),
                    juce::Justification::centredLeft, false);
    }

    // The tip: a square turned 45° on the edge facing the handle, half of it showing, its two outer edges
    // bordered and the body's border under it covered.
    const float reach = card::tip / juce::MathConstants<float>::sqrt2;
    const float edge = above ? body.getBottom() - 0.5f : body.getY() + 0.5f;
    const float direction = above ? 1.0f : -1.0f;
    juce::Path tip;
    tip.startNewSubPath (tipX - reach, edge - direction);
    tip.lineTo (tipX - reach, edge);
    tip.lineTo (tipX, edge + direction * reach);
    tip.lineTo (tipX + reach, edge);
    tip.lineTo (tipX + reach, edge - direction);
    tip.closeSubPath();
    g.setColour (staple::LookAndFeel::surface (*this, colour::menu));
    g.fillPath (tip);
    juce::Path outline;
    outline.startNewSubPath (tipX - reach, edge);
    outline.lineTo (tipX, edge + direction * reach);
    outline.lineTo (tipX + reach, edge);
    g.setColour (border);
    g.strokePath (outline, juce::PathStrokeType (1.0f));
}

bool HoverCard::contains (const juce::Component* component) const
{
    return component != nullptr
           && (component == this || isParentOf (component) || (strip != nullptr && (component == strip.get() || strip->isParentOf (component))));
}

bool HoverCard::hitTest (int x, int y) { return bodyArea().contains (x, y); }

void HoverCard::mouseEnter (const juce::MouseEvent&) { pointerOver = true; }

void HoverCard::mouseExit (const juce::MouseEvent& e)
{
    // Leaving one of its controls for the card itself is still on it.
    pointerOver = bodyArea().contains (e.getEventRelativeTo (this).position.toInt());
}

std::unique_ptr<juce::AccessibilityHandler> HoverCard::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

} // namespace plugkit::ui::eq
