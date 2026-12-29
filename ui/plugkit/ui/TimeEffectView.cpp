// New in plugkit, lifted from delay1's plugin/Visualizer.cpp and plugin/Body.cpp (delay1 at 923bc0d): its frame, view
// switch, state light, value pills and handles.

#include "TimeEffectView.h"
#include "staple/Help.h"
#include "staple/LookAndFeel.h"

#include "staple/Fonts.h"
#include "staple/Painting.h"
#include "staple/Tokens.h"
#include "staple/controls/HandlePainting.h"

#include <algorithm>
#include <array>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;


} // namespace

void TimeEffectView::configureFreeze (staple::IconButton& button, const juce::String& help)
{
    button.setTitle ("Freeze");
    button.setIcon (staple::Icon::freeze);
    button.setIconSize (15.0f);
    button.setLitColour (colour::freeze);
    button.setClickingTogglesState (true);
    button.setMomentaryHold (true);
    button.onStateChange = [&button, idle = help + " Click or tap Space to latch. Hold for a temporary freeze."] {
        const auto text = ! button.getToggleState() ? idle
                        : button.isHeldOn() ? juce::String ("Holding. Release after a long press to let new audio in. A quick tap latches Freeze.")
                                            : juce::String ("Latched. Freeze continues to block new input. Click or tap Space again to release.");
        staple::setLiveHelp (button, text, "Freeze");
    };
    button.onStateChange();
}

const char* TimeEffectView::missingSidechainText = "No sidechain connected. Send one from your DAW, or set Key to Internal.";

// ---- Handle -----------------------------------------------------------------------------------------------------

TimeEffectView::Handle::Handle (TimeEffectView& v, juce::RangedAudioParameter& p, const juce::String& t, Axis a, Dragged d)
    : KeyboardSlider (t), view (v), title (t), axis (a), dragged (std::move (d))
{
    setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    setAxis (a);
    attachTo (p);
}

void TimeEffectView::Handle::setAxis (Axis now)
{
    axis = now;
    if (const auto style = axis == Axis::vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal; getSliderStyle() != style)
        setSliderStyle (style);
    if (partner != nullptr)
        setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    else
        setMouseCursor (axis == Axis::vertical ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
}

void TimeEffectView::Handle::alsoDrags (Handle* other)
{
    jassert (other != this);
    partner = other;
    setAxis (axis);
}

TimeEffectView::Handle::~Handle()
{
    attachment.reset();
}

void TimeEffectView::Handle::attachTo (juce::RangedAudioParameter& p)
{
    if (attached == &p)
        return;
    attachment.reset();
    attached = &p;
    describe (p);
    setTitle (title);
    setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()));
    attachment = std::make_unique<juce::SliderParameterAttachment> (p, *this);
}

void TimeEffectView::Handle::place (juce::Point<float> centre, juce::Rectangle<float> grab)
{
    at = centre;
    grabArea = grab;
    const auto disc = juce::Rectangle<float> (2.0f * hitRadius, 2.0f * hitRadius).withCentre (centre);
    setBounds ((grab.isEmpty() ? disc : disc.getUnion (grab)).getSmallestIntegerContainer());
}

bool TimeEffectView::Handle::hitTest (int x, int y)
{
    const auto p = juce::Point<float> (static_cast<float> (x), static_cast<float> (y)) + getPosition().toFloat();
    return p.getDistanceFrom (at) <= hitRadius || grabArea.contains (p);
}

juce::MouseEvent TimeEffectView::Handle::inView (const juce::MouseEvent& e) const
{
    return e.eventComponent == &view ? e : e.getEventRelativeTo (&view);
}

void TimeEffectView::Handle::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown())
        return;
    view.readoutSide.reset();
    if (onGrab != nullptr)
        onGrab();
    startMouseDrag (inView (e), axis == Axis::vertical ? DragAxis::vertical : DragAxis::horizontal);
    if (partner != nullptr && partner->isEnabled() && partner->onGrab != nullptr)
        partner->onGrab();
    if (partner != nullptr && partner->isEnabled())
        partner->startMouseDrag (inView (e), partner->axis == Axis::vertical ? DragAxis::vertical : DragAxis::horizontal);
    view.repaint();
}

void TimeEffectView::Handle::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (inView (e));
    if (partner != nullptr && partner->isMouseDragging())
        partner->continueMouseDrag (inView (e));
}

void TimeEffectView::Handle::mouseUp (const juce::MouseEvent&)
{
    if (! isMouseDragging())
        return;
    endMouseDrag();
    if (partner != nullptr && partner->isMouseDragging())
    {
        partner->endMouseDrag();
        if (partner->onLetGo != nullptr)
            partner->onLetGo();
    }
    if (onLetGo != nullptr)
        onLetGo();
    view.repaint();
}

void TimeEffectView::Handle::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isMiddleButtonDown()) return;
    if (! isEnabled() || ! isDoubleClickReturnEnabled() || juce::approximatelyEqual (getValue(), getDoubleClickReturnValue()))
        return;
    const ScopedDragNotification gesture (*this);
    setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
}

void TimeEffectView::Handle::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // The wheel scrolls what holds the view rather than turning a handle.
    juce::Component::mouseWheelMove (e, wheel);
}

double TimeEffectView::Handle::valueDraggedBy (double from, float pixels, bool fine)
{
    return dragged != nullptr ? dragged (from, pixels, fine) : from;
}

void TimeEffectView::Handle::setHovered (bool now)
{
    if (hovered == now)
        return;
    hovered = now;
    view.repaint();
}

// ---- The view ---------------------------------------------------------------------------------------------------

TimeEffectView::TimeEffectView (const juce::String& name, const juce::StringArray& viewNames)
    : views ("View", viewNames, [this] (int index) {
          if (onViewPicked != nullptr)
              onViewPicked (index);
      })
{
    setName (name);
    setTitle (name);
    setOpaque (false);
    addAndMakeVisible (views);
    hintFade.apply = [this] (float) { repaint(); };
}

TimeEffectView::~TimeEffectView() = default;

void TimeEffectView::updateHints()
{
    const auto pointer = pointerOnScreen != nullptr ? pointerOnScreen() : juce::Desktop::getMousePosition();
    const bool looked = isShowing() && (getScreenBounds().contains (pointer) || hasKeyboardFocus (true));
    hintFade.towards (looked ? 1.0f : 0.0f);
}

std::unique_ptr<juce::AccessibilityHandler> TimeEffectView::createAccessibilityHandler()
{
    return createIgnoredAccessibilityHandler (*this);
}

void TimeEffectView::setView (int index)
{
    if (index != view()) readoutSide.reset();
    views.setChosen (index);
    repaint();
}

void TimeEffectView::setStateWords (const juce::String& running, const juce::String& frozenText)
{
    runningWord = running;
    frozenWord = frozenText;
    repaint (lightArea().toNearestInt().expanded (4));
}

void TimeEffectView::setFrozenCaption (const juce::String& text)
{
    caption = text;
    if (frozen)
        repaint();
}

void TimeEffectView::setCaptionPlace (CaptionPlace place)
{
    if (captionAt == place)
        return;
    captionAt = place;
    if (frozen)
        repaint();
}

void TimeEffectView::setFrozen (bool now)
{
    if (frozen == now)
        return;
    frozen = now;
    repaint();
}

juce::Colour TimeEffectView::accent() const { return frozen ? colour::freeze : staple::LookAndFeel::accent (*this, colour::curveMain); }

void TimeEffectView::setCornerName (const juce::String& name)
{
    if (cornerWord == name)
        return;
    cornerWord = name;
    repaint (topRow().toNearestInt());
}

void TimeEffectView::setMessage (const juce::String& text)
{
    if (shownMessage == text)
        return;
    shownMessage = text;
    repaint();
}

TimeEffectView::Handle& TimeEffectView::addHandle (juce::RangedAudioParameter& parameter, const juce::String& title, Handle::Axis axis,
                                                    Handle::Dragged dragged)
{
    handles.push_back (std::make_unique<Handle> (*this, parameter, title, axis, std::move (dragged)));
    addAndMakeVisible (*handles.back());
    return *handles.back();
}

TimeEffectView::Handle* TimeEffectView::handleAt (juce::Point<float> p) const
{
    for (auto it = handles.rbegin(); it != handles.rend(); ++it)
    {
        auto& h = **it;
        const auto local = (p - h.getPosition().toFloat()).roundToInt();
        if (h.isVisible() && h.getBounds().contains (p.roundToInt()) && h.hitTest (local.x, local.y))
            return &h;
    }
    return nullptr;
}

void TimeEffectView::addControl (juce::Component& control)
{
    if (std::find (controls.begin(), controls.end(), &control) != controls.end())
        return;
    controls.push_back (&control);
    addAndMakeVisible (control);
    control.toBack();
}

void TimeEffectView::removeControl (juce::Component& control)
{
    controls.erase (std::remove (controls.begin(), controls.end(), &control), controls.end());
    removeChildComponent (&control);
}

// ---- Layout -----------------------------------------------------------------------------------------------------

juce::Rectangle<float> TimeEffectView::topRow() const
{
    return { 0.0f, static_cast<float> (switchTop), static_cast<float> (getWidth()), static_cast<float> (staple::SegmentedSwitch::height) };
}

juce::Rectangle<float> TimeEffectView::openArea() const { return getLocalBounds().toFloat().withTrimmedBottom (static_cast<float> (covered)); }

void TimeEffectView::setCoveredBottom (int pixels)
{
    if (covered == pixels)
        return;
    covered = pixels;
    openAreaChanged();
    repaint();
}

juce::Rectangle<float> TimeEffectView::captionArea() const
{
    if (captionAt == CaptionPlace::top)
        return topRow();
    const auto row = static_cast<float> (staple::SegmentedSwitch::height);
    return { 0.0f, openArea().getBottom() - static_cast<float> (switchTop) - row, static_cast<float> (getWidth() - cornerRight), row };
}

juce::Rectangle<float> TimeEffectView::lightArea() const
{
    return { static_cast<float> (views.getRight()) + static_cast<float> (lightGap), static_cast<float> (views.getY()), static_cast<float> (lightWidth),
             static_cast<float> (staple::SegmentedSwitch::height) };
}

void TimeEffectView::resized()
{
    views.setBounds (switchLeft, switchTop, views.idealWidth(), staple::SegmentedSwitch::height);
}

bool TimeEffectView::hitTest (int x, int y)
{
    if (views.isVisible() && views.getBounds().contains (x, y))
        return true;
    if (handleAt ({ static_cast<float> (x), static_cast<float> (y) }) != nullptr)
        return true;
    return std::any_of (controls.begin(), controls.end(), [x, y] (juce::Component* c) {
        return c->isVisible() && c->getBounds().contains (x, y) && c->hitTest (x - c->getX(), y - c->getY());
    });
}

void TimeEffectView::mouseDown (const juce::MouseEvent& e)
{
    pressed = handleAt (e.position);
    if (pressed != nullptr)
        pressed->mouseDown (e.getEventRelativeTo (pressed));
}

void TimeEffectView::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed != nullptr)
        pressed->mouseDrag (e.getEventRelativeTo (pressed));
}

void TimeEffectView::mouseUp (const juce::MouseEvent& e)
{
    if (pressed != nullptr)
        pressed->mouseUp (e.getEventRelativeTo (pressed));
    pressed = nullptr;
}

void TimeEffectView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (auto* h = handleAt (e.position))
        h->mouseDoubleClick (e.getEventRelativeTo (h));
}

// ---- Painting ---------------------------------------------------------------------------------------------------

void TimeEffectView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    // No well and no outline: the view lies on the window's ground, and its edges dissolve. While Freeze holds, an icy
    // glow from the open area's middle that has thinned to nothing at its edges, so the tint never shows as a
    // box.
    if (frozen)
    {
        const auto open = openArea();
        juce::ColourGradient glow (colour::freeze.withAlpha (0.12f), 0.0f, 0.0f, colour::freeze.withAlpha (0.0f), 1.0f, 0.0f, true);
        glow.addColour (0.6, colour::freeze.withAlpha (0.06f));
        juce::FillType fill (glow);
        fill.transform = juce::AffineTransform::scale (open.getWidth() * 0.5f, open.getHeight() * 0.5f).translated (open.getCentreX(), open.getCentreY());
        g.setFillType (fill);
        g.fillRect (bounds);
    }
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (bounds.toNearestInt());
        paintView (g);
    }
    fades.paint (g, *this);
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (bounds.toNearestInt());
        paintOverFades (g);
    }
    if (frozen && caption.isNotEmpty())
    {
        // What Freeze is doing, across the top or at the bottom right.
        g.setFont (staple::capsLabelFont());
        g.setColour (colour::freeze.withAlpha (0.85f));
        g.drawText (caption, captionArea(), captionAt == CaptionPlace::top ? juce::Justification::centred : juce::Justification::centredRight, false);
    }
    paintMessage (g);
}

void TimeEffectView::paintOverChildren (juce::Graphics& g)
{
    // The State Light: curve-main while the sound runs, ice while Freeze holds it.
    if (hasStateLight())
        staple::paintStateLight (g, lightArea(), accent(), stateText());

    if (cornerWord.isNotEmpty())
    {
        g.setColour (colour::text3);
        g.setFont (staple::capsLabelFont());
        g.drawText (cornerWord.toUpperCase(), topRow().withTrimmedRight (static_cast<float> (cornerRight)), juce::Justification::centredRight, false);
    }
}

void TimeEffectView::paintMessage (juce::Graphics& g) const
{
    if (shownMessage.isEmpty())
        return;
    const auto font = staple::font (size::fs4, staple::Weight::medium);
    const float w = static_cast<float> (staple::textWidth (font, shownMessage)) + 40.0f;
    const auto box = juce::Rectangle<float> (std::min (w, static_cast<float> (getWidth()) - 20.0f), 40.0f).withCentre (openArea().getCentre());
    g.setColour (colour::dialog);
    g.fillRoundedRectangle (box, size::r2);
    g.setColour (colour::anSc.withAlpha (0.6f));
    g.drawRoundedRectangle (box.reduced (0.5f), size::r2, 1.0f);
    g.setColour (colour::text1);
    g.setFont (font);
    g.drawFittedText (shownMessage, box.toNearestInt().reduced (12, 2), juce::Justification::centred, 2);
}

TimeEffectView::Handle* TimeEffectView::readoutHandle() const
{
    Handle* active = nullptr;
    int priority = 0;
    for (const auto& h : handles)
    {
        if (! h->isVisible()) continue;
        const int rank = h->isDragged() ? (h->alsoDragged() ? 4 : 3)
                       : h->isHovered() ? 2 : h->hasKeyboardFocus (false) ? 1 : 0;
        if (rank > priority)
        {
            active = h.get();
            priority = rank;
        }
    }
    return active;
}

bool TimeEffectView::LabelSpace::fits (Box box) const
{
    return safe.contains (box) && std::none_of (occupied.begin(), occupied.end(),
                                               [box] (Box other) { return box.intersects (other); });
}

TimeEffectView::LabelSpace::Box TimeEffectView::LabelSpace::place (juce::Point<float> p, float w, float height,
                                                                  Placement preferred, float below, bool live,
                                                                  std::optional<std::size_t>* side) const
{
    if (safe.isEmpty() || height > safe.getHeight()) return {};
    const auto box = Box (std::min (w, safe.getWidth()), height).withCentre (p).constrainedWithin (safe);
    std::array candidates { box.withY (p.y - 15 - height), box.withY (std::max (p.y + 15, below)),
                            box.withX (p.x + 15), box.withX (p.x - 15 - box.getWidth()) };
    switch (preferred)
    {
        case Placement::above: break;
        case Placement::below: std::swap (candidates[0], candidates[1]); break;
        case Placement::right: std::swap (candidates[0], candidates[2]); break;
        case Placement::left: std::swap (candidates[0], candidates[3]); break;
        case Placement::leftArrow: candidates[0].setX (p.x - 18); break;
        case Placement::rightArrow: candidates[0].setX (p.x + 18 - box.getWidth()); break;
    }
    if (side && *side && fits (candidates[**side])) return candidates[**side];
    for (std::size_t i = 0; i < candidates.size(); ++i)
        if (fits (candidates[i]))
        {
            if (side) *side = i;
            return candidates[i];
        }
    if (live)
        for (float shift = 8; shift < std::max (safe.getWidth(), safe.getHeight()); shift += 8)
            for (auto candidate : { box.translated (0, -shift), box.translated (0, shift),
                                    box.translated (shift, 0), box.translated (-shift, 0) })
                if (fits (candidate))
                    return candidate;
    return {};
}

juce::Rectangle<float> TimeEffectView::paintReadout (juce::Graphics& g, juce::Point<float> anchor, const juce::String& text,
                                                      LabelSpace space, Placement preferred, const Handle* handle,
                                                      const juce::String& secondAxis) const
{
    const auto separator = juce::String::fromUTF8 (" \xc2\xb7 ");
    const auto labelFont = staple::readoutLabelFont();
    const auto valueFont = staple::readoutValueFont();
    const auto* partner = handle && secondAxis.isNotEmpty() ? handle->alsoDragged() : nullptr;
    // The first separator divides the caption from the value. Tempo and tap
    // values may themselves contain separators.
    const auto measure = [&] (const juce::String& reading, const Handle* axis) {
        return static_cast<float> (staple::textWidth (labelFont, reading.upToFirstOccurrenceOf (separator, false, false))
                                   + staple::textWidth (valueFont, reading.fromFirstOccurrenceOf (separator, false, false)))
               + (axis ? 26.0f : 7.0f);
    };
    constexpr float columnGap = 14.0f;
    const float primary = measure (text, handle);
    const float width = 18.0f + primary + (partner ? columnGap + measure (secondAxis, partner) : 0.0f);
    const auto box = space.place (anchor, width, pillHeight, preferred, 0, true,
                                  handle && handle->isDragged() ? &readoutSide : nullptr);
    if (box.isEmpty()) return {};
    staple::drawReadoutCardBackground (g, box, *this, accent());
    auto row = box.reduced (9, 0);
    const auto draw = [&] (juce::Rectangle<float> area, const juce::String& reading, const Handle* axis) {
        if (axis)
        {
            g.setColour (accent());
            g.setFont (valueFont);
            g.drawText (juce::String::charToString (axis->dragAxis() == Handle::Axis::vertical ? 0x2195 : 0x2194),
                        area.removeFromLeft (13), juce::Justification::centred);
            area.removeFromLeft (6);
        }
        const auto label = reading.upToFirstOccurrenceOf (separator, false, false);
        g.setColour (colour::text2);
        g.setFont (labelFont);
        g.drawText (label, area.removeFromLeft (static_cast<float> (staple::textWidth (labelFont, label))),
                    juce::Justification::centredLeft, false);
        g.setColour (staple::LookAndFeel::ink (*this, colour::text1));
        g.setFont (valueFont);
        g.drawText (reading.fromFirstOccurrenceOf (separator, false, false), area, juce::Justification::centredRight, false);
    };
    if (partner)
    {
        draw (row.removeFromLeft (primary), text, handle);
        row.removeFromLeft (columnGap);
        draw (row, secondAxis, partner);
    }
    else draw (row, text, handle);
    return box;
}

void TimeEffectView::paintPill (juce::Graphics& g, juce::Point<float> anchor, const juce::String& text, bool lit, bool rightOf) const
{
    if (! lit) return;
    const auto safe = openArea().withTop (topRow().getBottom()).reduced (4);
    const auto grab = juce::Rectangle<float> (2 * hitRadius, 2 * hitRadius).withCentre (anchor);
    paintReadout (g, anchor, text, { safe, { &grab, 1 } }, rightOf ? Placement::right : Placement::left);
}

void TimeEffectView::paintHandle (juce::Graphics& g, const Handle& handle)
{
    staple::handles::paint (g, handle.centre(), { handleRadius, handle.isDragged() || handle.hasKeyboardFocus (false), handle.isHovered(), 1.0f, staple::LookAndFeel::accent (handle, colour::curveMain) });
}

void TimeEffectView::paintRing (juce::Graphics& g, juce::Point<float> centre, bool lit, bool filled) const
{
    const auto disc = juce::Rectangle<float> (2.0f * handleRadius, 2.0f * handleRadius).withCentre (centre);
    if (filled)
    {
        g.setColour (colour::bg0);
        g.fillEllipse (disc);
    }
    g.setColour (accent());
    g.drawEllipse (disc, lit ? 2.5f : 1.8f);
}

} // namespace plugkit::ui
