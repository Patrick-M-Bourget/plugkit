// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at 07e2e62): its ThresholdLine and DepthLine.

#include "plugkit/ui/staple/LookAndFeel.h"
#include "ThresholdLine.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"
#include "staple/controls/HandlePainting.h"

#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// Keep a white signal trace from passing through the value while a guide is lit.
void paintCaption (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area)
{
    const auto font = staple::labelFont().withExtraKerningFactor (size::capsTracking);
    const float width = std::min (area.getWidth(), juce::GlyphArrangement::getStringWidth (font, text));
    g.setColour (colour::bg0.withAlpha (0.72f));
    const auto bounds = area.removeFromRight (width);
    g.fillRoundedRectangle (bounds.expanded (4, 1), 4);
    g.setFont (font);
    g.setColour (colour::text1);
    g.drawText (text, bounds, juce::Justification::centredRight, false);
}

juce::Font pillFont() { return staple::font (size::fs2, staple::Weight::semiBold); }

// A vertical slider with no text box, on a parameter's range: the line takes its look and its mouse itself.
void setUp (KeyboardSlider& slider, juce::RangedAudioParameter& parameter, const juce::String& name)
{
    slider.setName (name);
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    slider.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    slider.setArrowSteps (1.0, 0.1);
    slider.describe (parameter);
}

// The dB a pixel of a graph height px tall covers, on a scale reaching scale down; a quarter of that while fine.
double dbPerPixel (double scale, int height, bool fine)
{
    return scale / std::max (1, height) * (fine ? 0.25 : 1.0);
}
} // namespace

// ---- ThresholdLine ---------------------------------------------------------------------------------------------

ThresholdLine::ThresholdLine (juce::RangedAudioParameter& threshold, double scaleDb, Attach attach)
    : KeyboardSlider ("Threshold Line"), scale (scaleDb)
{
    jassert (scaleDb > 0.0);
    setUp (*this, threshold, "Threshold Line");
    if (attach == Attach::itself)
        attachment.emplace (threshold, *this);
    else
    {
        // The range and the reading the attachment would give it; the owner's attachment moves it from here.
        const auto& range = threshold.getNormalisableRange();
        setNormalisableRange ({ range.start, range.end, range.interval, range.skew, range.symmetricSkew });
        setValue (threshold.convertFrom0to1 (threshold.getValue()), juce::dontSendNotification);
    }
    onValueChange = [this] { repaint(); };
}

ThresholdLine::~ThresholdLine() = default;

juce::String ThresholdLine::pillText (double db)
{
    const auto magnitude = juce::String (std::abs (db), 1);
    return (db < -0.05 ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String()) + magnitude + " dB";
}

std::optional<float> ThresholdLine::position() const
{
    const double db = getValue();
    if (db < -scale)
        return std::nullopt;
    return static_cast<float> (juce::jlimit (0.0, 1.0, -db / scale));
}

float ThresholdLine::lineY() const
{
    const float h = static_cast<float> (getHeight());
    return juce::jlimit (0.5f, std::max (0.5f, h - 0.5f), position().value_or (1.0f) * h);
}

juce::Rectangle<float> ThresholdLine::pillBounds() const
{
    const float width = static_cast<float> (staple::textWidth (pillFont(), pillText (getValue()))) + 18.0f;
    const float y = juce::jlimit (2.0f, std::max (2.0f, static_cast<float> (getHeight()) - pillHeight - 2.0f), lineY() - pillHeight / 2.0f);
    const juce::Rectangle<float> pill { pillLeft, y, width, pillHeight };
    if (! clearOf.isEmpty() && pill.getBottom() > clearOf.getY() && pill.getY() < clearOf.getBottom())
        return pill.withX (clearOf.getRight() + pillLeft);
    return pill;
}

juce::Point<float> ThresholdLine::handleCentre() const
{
    return { static_cast<float> (getWidth()) - handleInset, lineY() };
}

void ThresholdLine::keepPillClearOf (juce::Rectangle<float> area)
{
    clearOf = area;
    repaint();
}

bool ThresholdLine::valueShown() const { return (hovered || isMouseDragging()) || focusedByKeyboard(); }

void ThresholdLine::paint (juce::Graphics& g)
{
    if (! position())
        return;
    const bool dragging = isMouseDragging();
    // Lit, and its value pill showing, only while hovered, dragged or focused: at rest the graph shows the line alone
    // (Pat, 2026-12-13: a graph's value pills show only on hover or drag, one rule for the suite).
    const bool lit = valueShown() || controlHighlighted;
    const float y = lineY();
    const auto pill = pillBounds();
    // The line, from the pill (or the left edge while it is hidden) to the right edge, brighter while it is lit.
    const float from = valueShown() ? pill.getRight() : 0.0f;
    g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain).withMultipliedAlpha (lit ? 0.95f : 0.7f));
    g.fillRect (juce::Rectangle<float> (from, y - (lit ? 1.0f : 0.5f), std::max (0.0f, static_cast<float> (getWidth()) - from), lit ? 2.0f : 1.0f));
    if (valueShown())
    {
        // The pill: curve-main with menu text.
        g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain));
        g.fillRoundedRectangle (pill, pill.getHeight() / 2.0f);
        g.setColour (colour::menu);
        g.setFont (pillFont());
        g.drawText (pillText (getValue()), pill, juce::Justification::centred, false);
    }
    staple::handles::paint (g, handleCentre(), { handleRadius, dragging || focusedByKeyboard(), hovered, 1.0f, staple::LookAndFeel::accent (*this, colour::curveMain) });
}

bool ThresholdLine::hitTest (int x, int y)
{
    if (! position())
        return false;
    const juce::Point<float> p { static_cast<float> (x), static_cast<float> (y) };
    // The pill takes the mouse only while it shows, so the pointer can move from the line onto it.
    return std::abs (p.y - lineY()) <= grabDistance || (valueShown() && pillBounds().contains (p))
        || p.getDistanceFrom (handleCentre()) <= hitRadius;
}

void ThresholdLine::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
    repaint();
}

void ThresholdLine::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void ThresholdLine::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
    updateGuide();
}

double ThresholdLine::valueDraggedBy (double from, float pixels, bool fine)
{
    // Up is louder, on the graph's own dB scale.
    return juce::jlimit (getMinimum(), getMaximum(), from + static_cast<double> (pixels) * dbPerPixel (scale, getHeight(), fine));
}

// ---- DepthLine -------------------------------------------------------------------------------------------------

DepthLine::DepthLine (juce::RangedAudioParameter& depth, juce::RangedAudioParameter& thresholdParameter, const juce::String& captionText,
                      double scaleDb)
    : KeyboardSlider ("Depth Line"),
      scale (scaleDb),
      caption (captionText),
      attachment (depth, *this),
      thresholdAttachment (thresholdParameter, [this] (float db) {
          threshold = db;
          repaint();
      })
{
    jassert (scaleDb > 0.0);
    setUp (*this, depth, "Depth Line");
    onValueChange = [this] { repaint(); };
    thresholdAttachment.sendInitialUpdate();
}

DepthLine::~DepthLine() = default;

float DepthLine::yOf (double db) const
{
    return static_cast<float> (-db / scale) * static_cast<float> (getHeight());
}

float DepthLine::floorY() const
{
    const float lowest = std::max (0.5f, static_cast<float> (getHeight()) - std::max (0.5f, lowestFromBottom));
    return juce::jlimit (0.5f, lowest, yOf (threshold - getValue()));
}

std::optional<juce::Point<float>> DepthLine::handleCentre() const
{
    if (threshold < -scale)
        return std::nullopt;
    return juce::Point<float> { static_cast<float> (getWidth()) - ThresholdLine::handleInset, floorY() };
}

juce::Rectangle<float> DepthLine::captionBounds() const
{
    const auto centre = handleCentre().value_or (juce::Point<float> {});
    const float width = 92.0f, height = 16.0f;
    const float y = juce::jlimit (0.0f, std::max (0.0f, static_cast<float> (getHeight()) - height), centre.y - height / 2.0f);
    return { centre.x - ThresholdLine::handleRadius - 8.0f - width, y, width, height };
}

void DepthLine::keepFloorAbove (float fromBottom)
{
    lowestFromBottom = std::max (0.0f, fromBottom);
    repaint();
}

bool DepthLine::captionShown() const { return (hovered || focusedByKeyboard()) && ! isMouseDragging(); }

void DepthLine::paint (juce::Graphics& g)
{
    const auto centre = handleCentre();
    if (! centre)
        return;
    const bool dragging = isMouseDragging();
    const bool lit = controlHighlighted || hovered || isMouseDragging() || focusedByKeyboard();
    const float top = juce::jlimit (0.5f, std::max (0.5f, static_cast<float> (getHeight()) - 0.5f), yOf (threshold));
    const float bottom = centre->y;
    const float width = static_cast<float> (getWidth());

    // The drop: how far down the signal goes, shaded faintly across the graph and more strongly by the handle, with the
    // bracket from the Threshold Line down to the floor.
    if (bottom > top)
    {
        g.setColour (colour::dynRange.withAlpha (lit ? 0.10f : 0.06f));
        g.fillRect (juce::Rectangle<float> (0.0f, top, width, bottom - top));
        g.setColour (colour::dynRange.withAlpha (lit ? 0.32f : 0.22f));
        g.fillRect (juce::Rectangle<float> (centre->x - 10.0f, top, 20.0f, bottom - top));
        g.setColour (colour::dynRange.withAlpha (0.9f));
        g.fillRect (juce::Rectangle<float> (centre->x - 0.75f, top, 1.5f, bottom - top));
    }

    // The floor, dashed.
    const float dashes[] = { 5.0f, 4.0f };
    juce::Path floor, dashed;
    floor.startNewSubPath (0.0f, bottom);
    floor.lineTo (width, bottom);
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, floor, dashes, 2);
    g.setColour (colour::dynRange.withAlpha (lit ? 0.85f : 0.55f));
    g.fillPath (dashed);

    // Its caption, left of the handle, only while hovered or focused; a drag shows the readout card instead (Pat,
    // 2026-12-13: a graph's values show only on hover or drag).
    const auto value = ThresholdLine::pillText (getValue());
    if (captionShown())
    {
        paintCaption (g, caption.toUpperCase() + " " + value, captionBounds());
    }

    // The suite's range handle, as eq1's Dynamic Range Handle: a depth is a range dragged down from the Threshold.
    staple::handles::paintRangeHandle (g, *centre, colour::dynRange, lit ? 1.0f : 0.55f);
    if (dragging)
        staple::handles::paintReadout (g, *centre, ThresholdLine::handleRadius, width, caption, value, this);
}

bool DepthLine::hitTest (int x, int y)
{
    const auto centre = handleCentre();
    if (! centre)
        return false;
    const juce::Point<float> p { static_cast<float> (x), static_cast<float> (y) };
    return staple::handles::rangeHandleArea (*centre).contains (p) || (captionShown() && captionBounds().contains (p));
}

void DepthLine::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
    repaint();
}

void DepthLine::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void DepthLine::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
    updateGuide();
}

double DepthLine::valueDraggedBy (double from, float pixels, bool fine)
{
    // Down is deeper, on the graph's own dB scale.
    return juce::jlimit (getMinimum(), getMaximum(), from - static_cast<double> (pixels) * dbPerPixel (scale, getHeight(), fine));
}

// ---- CloseLine -------------------------------------------------------------------------------------------------

CloseLine::CloseLine (juce::RangedAudioParameter& offset, juce::RangedAudioParameter& thresholdParameter, const juce::String& captionText,
                      double scaleDb)
    : KeyboardSlider ("Close Line"),
      scale (scaleDb),
      caption (captionText),
      attachment (offset, *this),
      thresholdAttachment (thresholdParameter, [this] (float db) {
          threshold = db;
          repaint();
      })
{
    jassert (scaleDb > 0.0);
    setUp (*this, offset, "Close Line");
    onValueChange = [this] { repaint(); };
    thresholdAttachment.sendInitialUpdate();
}

CloseLine::~CloseLine() = default;

float CloseLine::yOf (double db) const
{
    return static_cast<float> (-db / scale) * static_cast<float> (getHeight());
}

float CloseLine::lineY() const
{
    const float h = static_cast<float> (getHeight());
    return juce::jlimit (0.5f, std::max (0.5f, h - 0.5f), yOf (threshold - getValue()));
}

std::optional<juce::Point<float>> CloseLine::handleCentre() const
{
    if (threshold < -scale)
        return std::nullopt;
    return juce::Point<float> { static_cast<float> (getWidth()) - closeInset, lineY() };
}

juce::Rectangle<float> CloseLine::captionBounds() const
{
    const auto centre = handleCentre().value_or (juce::Point<float> {});
    const float width = 160.0f, height = 16.0f;
    const float y = juce::jlimit (0.0f, std::max (0.0f, static_cast<float> (getHeight()) - height), centre.y + 4.0f);
    return { centre.x - ThresholdLine::handleRadius - 8.0f - width, y, width, height };
}

bool CloseLine::captionShown() const { return (hovered || focusedByKeyboard()) && ! isMouseDragging(); }

void CloseLine::paint (juce::Graphics& g)
{
    const auto centre = handleCentre();
    if (! centre)
        return;
    const bool dragging = isMouseDragging();
    const bool lit = controlHighlighted || hovered || dragging || focusedByKeyboard();
    const float y = centre->y;
    const float width = static_cast<float> (getWidth());

    // The line, dashed, in the Threshold Line's colour at a lower strength.
    const float dashes[] = { 4.0f, 4.0f };
    juce::Path line, dashed;
    line.startNewSubPath (0.0f, y);
    line.lineTo (width, y);
    juce::PathStrokeType (lit ? 1.5f : 1.0f).createDashedStroke (dashed, line, dashes, 2);
    g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain).withMultipliedAlpha (lit ? 0.75f : 0.4f));
    g.fillPath (dashed);

    // Its caption under the line, left of the handle, only while hovered or focused; a drag shows the readout card.
    const auto value = juce::String (getValue(), 2) + " dB";
    if (captionShown() || controlHighlighted)
    {
        // The dial reports the offset. The graph gives the resulting level.
        const auto text = controlHighlighted ? "CLOSE " + ThresholdLine::pillText (threshold - getValue())
                                             : caption.toUpperCase() + " " + value;
        paintCaption (g, text, captionBounds());
    }

    staple::handles::paint (g, *centre, { ThresholdLine::handleRadius - 1.5f, dragging || focusedByKeyboard(), hovered, lit ? 0.9f : 0.6f, staple::LookAndFeel::accent (*this, colour::curveMain) });
    if (dragging)
        staple::handles::paintReadout (g, *centre, ThresholdLine::handleRadius, width, caption, value, this);
}

bool CloseLine::hitTest (int x, int y)
{
    const auto centre = handleCentre();
    if (! centre)
        return false;
    const juce::Point<float> p { static_cast<float> (x), static_cast<float> (y) };
    return std::abs (p.y - centre->y) <= ThresholdLine::grabDistance || p.getDistanceFrom (*centre) <= ThresholdLine::hitRadius
        || (captionShown() && captionBounds().contains (p));
}

void CloseLine::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled() && e.mods.isLeftButtonDown())
        startMouseDrag (e);
    repaint();
}

void CloseLine::mouseDrag (const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void CloseLine::mouseUp (const juce::MouseEvent&)
{
    endMouseDrag();
    updateGuide();
}

double CloseLine::valueDraggedBy (double from, float pixels, bool fine)
{
    // Down is more, on the graph's own dB scale.
    return juce::jlimit (getMinimum(), getMaximum(), from - static_cast<double> (pixels) * dbPerPixel (scale, getHeight(), fine));
}

} // namespace plugkit::ui
