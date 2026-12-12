// New in plugkit, lifted from delay1's plugin/Visualizer.cpp and plugin/Body.cpp (delay1 at 923bc0d): its frame, view
// switch, state light, value pills and handles.

#include "TimeEffectView.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"
#include "staple/controls/HandlePainting.h"

#include <algorithm>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

juce::Font pillFont() { return staple::font (size::fs3, staple::Weight::semiBold); }
} // namespace

const char* TimeEffectView::missingSidechainText = "No sidechain connected. Send one from your DAW, or set Key to Input.";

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
    setMouseCursor (axis == Axis::vertical ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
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
    if (! isEnabled() || ! e.mods.isLeftButtonDown())
        return;
    if (onGrab != nullptr)
        onGrab();
    startMouseDrag (inView (e), axis == Axis::vertical ? DragAxis::vertical : DragAxis::horizontal);
    view.repaint();
}

void TimeEffectView::Handle::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (inView (e));
}

void TimeEffectView::Handle::mouseUp (const juce::MouseEvent&)
{
    if (! isMouseDragging())
        return;
    endMouseDrag();
    if (onLetGo != nullptr)
        onLetGo();
    view.repaint();
}

void TimeEffectView::Handle::mouseDoubleClick (const juce::MouseEvent&)
{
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
}

TimeEffectView::~TimeEffectView() = default;

std::unique_ptr<juce::AccessibilityHandler> TimeEffectView::createAccessibilityHandler()
{
    return createIgnoredAccessibilityHandler (*this);
}

void TimeEffectView::setView (int index)
{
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

juce::Colour TimeEffectView::accent() const { return frozen ? colour::freeze : colour::curveMain; }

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

// ---- Layout -----------------------------------------------------------------------------------------------------

juce::Rectangle<float> TimeEffectView::topRow() const
{
    return { 0.0f, static_cast<float> (switchTop), static_cast<float> (getWidth()), static_cast<float> (staple::SegmentedSwitch::height) };
}

juce::Rectangle<float> TimeEffectView::captionArea() const
{
    if (captionAt == CaptionPlace::top)
        return topRow();
    const auto row = static_cast<float> (staple::SegmentedSwitch::height);
    return { 0.0f, static_cast<float> (getHeight() - switchTop) - row, static_cast<float> (getWidth() - cornerRight), row };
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
    return handleAt ({ static_cast<float> (x), static_cast<float> (y) }) != nullptr;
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
    // The view's ground: a dark well, icy while Freeze holds.
    g.setColour (colour::shadow.withAlpha (0.22f));
    g.fillRoundedRectangle (bounds, size::r3);
    if (frozen)
    {
        g.setGradientFill (juce::ColourGradient (colour::freeze.withAlpha (0.10f), bounds.getCentreX(), bounds.getY(), colour::freeze.withAlpha (0.02f),
                                                 bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, size::r3);
    }
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (bounds.toNearestInt());
        paintView (g);
    }
    if (frozen && caption.isNotEmpty())
    {
        // What Freeze is doing, across the top or at the bottom right.
        g.setFont (staple::capsLabelFont());
        g.setColour (colour::freeze.withAlpha (0.85f));
        g.drawText (caption, captionArea(), captionAt == CaptionPlace::top ? juce::Justification::centred : juce::Justification::centredRight, false);
    }
    g.setColour (colour::line1);
    g.drawRoundedRectangle (bounds.reduced (0.5f), size::r3, 1.0f);
    paintMessage (g);
}

void TimeEffectView::paintOverChildren (juce::Graphics& g)
{
    // The State Light: curve-main while the sound runs, ice while Freeze holds it.
    const auto area = lightArea();
    g.setColour (accent());
    g.fillEllipse (juce::Rectangle<float> (area.getX(), area.getCentreY() - 3.5f, 7.0f, 7.0f));
    g.setColour (colour::text2);
    g.setFont (staple::capsLabelFont());
    g.drawText (stateText().toUpperCase(), area.withTrimmedLeft (15.0f), juce::Justification::centredLeft, false);

    if (cornerWord.isNotEmpty())
    {
        g.setColour (colour::text3);
        g.drawText (cornerWord.toUpperCase(), topRow().withTrimmedRight (static_cast<float> (cornerRight)), juce::Justification::centredRight, false);
    }
}

void TimeEffectView::paintMessage (juce::Graphics& g) const
{
    if (shownMessage.isEmpty())
        return;
    const auto font = staple::font (size::fs4, staple::Weight::medium);
    const float w = static_cast<float> (staple::textWidth (font, shownMessage)) + 40.0f;
    const auto box = juce::Rectangle<float> (std::min (w, static_cast<float> (getWidth()) - 20.0f), 40.0f).withCentre (getLocalBounds().toFloat().getCentre());
    g.setColour (colour::dialog);
    g.fillRoundedRectangle (box, size::r2);
    g.setColour (colour::anSc.withAlpha (0.6f));
    g.drawRoundedRectangle (box.reduced (0.5f), size::r2, 1.0f);
    g.setColour (colour::text1);
    g.setFont (font);
    g.drawFittedText (shownMessage, box.toNearestInt().reduced (12, 2), juce::Justification::centred, 2);
}

void TimeEffectView::paintPill (juce::Graphics& g, juce::Point<float> anchor, const juce::String& text, bool lit, bool rightOf) const
{
    const float w = static_cast<float> (staple::textWidth (pillFont(), text)) + pillPadding, h = pillHeight;
    auto pill = juce::Rectangle<float> (w, h).withCentre (anchor);
    pill.setX (rightOf ? anchor.x + pillGap : anchor.x - pillGap - w);
    // Kept inside the view.
    const auto bounds = getLocalBounds().toFloat().reduced (4.0f);
    pill.setX (juce::jlimit (bounds.getX(), std::max (bounds.getX(), bounds.getRight() - w), pill.getX()));
    pill.setY (juce::jlimit (bounds.getY(), std::max (bounds.getY(), bounds.getBottom() - h), pill.getY()));
    const auto tint = accent();
    g.setColour (lit ? tint : colour::menu.withAlpha (0.92f));
    g.fillRoundedRectangle (pill, h / 2.0f);
    g.setColour (tint.withAlpha (lit ? 1.0f : 0.75f));
    g.drawRoundedRectangle (pill.reduced (0.5f), h / 2.0f, 1.0f);
    g.setColour (lit ? colour::menu : tint);
    g.setFont (pillFont());
    g.drawText (text, pill, juce::Justification::centred, false);
}

void TimeEffectView::paintHandle (juce::Graphics& g, const Handle& handle)
{
    staple::handles::paint (g, handle.centre(), { handleRadius, handle.isDragged() || handle.hasKeyboardFocus (false), handle.isHovered(), 1.0f });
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
