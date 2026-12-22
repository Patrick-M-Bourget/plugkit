// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 923bc0d): its Field view's floor.

#include "FieldFloor.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

#include <algorithm>
#include <cmath>

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// A level in dBFS as a share of 60 dB.
double share60 (double db) { return std::clamp ((db + 60.0) / 60.0, 0.0, 1.0); }
} // namespace

void FieldFloor::setArea (juce::Rectangle<float> viewBounds) { bounds = viewBounds; }

void FieldFloor::setTimeScale (double seconds, double depth)
{
    jassert (seconds > 0.0);
    unitSeconds = seconds;
    unitDepth = depth;
}

double FieldFloor::depthOf (double seconds) const { return unitDepth * seconds / unitSeconds; }

double FieldFloor::scaleOf (double depth) { return 1.0 / (1.0 + depth); }

juce::Rectangle<float> FieldFloor::floor() const { return bounds.withTrimmedBottom (bottomMargin); }

float FieldFloor::horizon() const
{
    const auto f = floor();
    return f.getY() + horizonShare * f.getHeight() + horizonDrop;
}

juce::Point<float> FieldFloor::point (double depth, double pan) const
{
    const auto f = floor();
    const float h = horizon();
    const auto s = static_cast<float> (scaleOf (depth));
    return { f.getCentreX() + static_cast<float> (pan) * f.getWidth() * panShare * s, h + (f.getBottom() - h) * s };
}

float FieldFloor::scaleAt (float y) const
{
    const float h = horizon();
    return (y - h) / std::max (1.0f, floor().getBottom() - h);
}

juce::Point<float> FieldFloor::inputPoint() const { return point (0.0, 0.0).translated (0.0f, -34.0f); }

float FieldFloor::inputRadius (double inputDb) { return 18.0f + 12.0f * static_cast<float> (share60 (inputDb)); }

juce::Point<float> FieldFloor::widthArrow (bool right) const
{
    const float inset = std::min (arrowInset, bounds.getWidth() * 0.22f);
    return { right ? bounds.getRight() - inset : bounds.getX() + inset, bounds.getBottom() - arrowRise };
}

juce::Rectangle<float> FieldFloor::widthGrab (bool right) const { return juce::Rectangle<float> (40.0f, 24.0f).withCentre (widthArrow (right)); }

void FieldFloor::paintGrid (juce::Graphics& g) const
{
    // Lines running into the distance, the centre one brighter.
    for (int i = -12; i <= 12; ++i)
    {
        const double pan = i / 4.0;
        g.setColour (i == 0 ? colour::gridMajor : colour::gridMinor.withMultipliedAlpha (2.2f));
        g.drawLine (juce::Line<float> (point (farDepth, pan), point (0.0, pan)), 1.0f);
    }
}

void FieldFloor::paintDepthMarks (juce::Graphics& g, const std::vector<Mark>& marks, std::optional<float> keepClearOfY) const
{
    g.setFont (staple::font (size::fs2));
    float lastLabelY = bounds.getBottom();
    for (const auto& mark : marks)
    {
        if (scaleOf (mark.depth) < faintestScale)
            break;
        const auto left = point (mark.depth, -1.6), right = point (mark.depth, 1.6);
        g.setColour (colour::gridMajor);
        g.drawLine (juce::Line<float> (left, right), 1.0f);
        const auto label = juce::Rectangle<float> (std::min (right.x + 6.0f, bounds.getRight() - 90.0f), right.y - 8.0f, 84.0f, 16.0f);
        if (lastLabelY - label.getCentreY() < 16.0f || (keepClearOfY.has_value() && label.expanded (0.0f, 6.0f).contains (label.getX(), *keepClearOfY)))
            continue;
        lastLabelY = label.getCentreY();
        g.setColour (colour::text4);
        g.drawText (mark.text, label, juce::Justification::centredLeft, false);
    }
}

void FieldFloor::paintInput (juce::Graphics& g, double inputDb, float hints) const
{
    // Your input, at the front centre, as big as it is loud.
    const auto front = inputPoint();
    const float radius = inputRadius (inputDb);
    g.setColour (colour::text1.withAlpha (0.10f));
    g.fillEllipse (juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (front));
    g.setColour (colour::text3.withMultipliedAlpha (hints));
    g.setFont (staple::font (size::fs2));
    g.drawText ("your input", juce::Rectangle<float> (front.x - 50.0f, front.y + radius + 2.0f, 100.0f, 14.0f), juce::Justification::centred, false);
}

void FieldFloor::paintWidth (juce::Graphics& g, const juce::String& readout, bool leftLit, bool rightLit, juce::Colour accent,
                             float hints) const
{
    // An arrow at each edge of the floor, pointing outwards.
    for (const bool right : { false, true })
    {
        const auto at = widthArrow (right);
        const bool lit = right ? rightLit : leftLit;
        g.setColour (lit ? accent : accent.withAlpha (0.8f * hints));
        g.drawArrow (juce::Line<float> (at.x + (right ? -16.0f : 16.0f), at.y, at.x + (right ? 16.0f : -16.0f), at.y), lit ? 2.5f : 1.8f, 9.0f, 9.0f);
    }
    if (readout.isNotEmpty())
    {
        // The readout shows whole while either arrow is lit (hovered or dragged), as a value pill does.
        g.setColour (colour::text2.withMultipliedAlpha (leftLit || rightLit ? 1.0f : hints));
        g.setFont (staple::font (size::fs3));
        const auto left = widthArrow (false);
        g.drawText (readout, juce::Rectangle<float> (left.x - 60.0f, left.y - 30.0f, 120.0f, 16.0f), juce::Justification::centred, false);
    }
    // The L and R corners.
    g.setFont (staple::font (size::fs4, staple::Weight::semiBold));
    g.setColour (colour::text3.withMultipliedAlpha (hints));
    g.drawText ("L", juce::Rectangle<float> (bounds.getX() + 14.0f, bounds.getBottom() - 30.0f, 20.0f, 18.0f), juce::Justification::centred, false);
    g.drawText ("R", juce::Rectangle<float> (bounds.getRight() - 34.0f, bounds.getBottom() - 30.0f, 20.0f, 18.0f), juce::Justification::centred, false);
}

double FieldFloor::widthDraggedBy (double from, float pixels, bool fine, bool rightArrow, juce::Range<double> range, float throwPixels)
{
    const double outwards = static_cast<double> (rightArrow ? pixels : -pixels) * (fine ? 0.25 : 1.0);
    return std::clamp (from + outwards / std::max (1.0f, throwPixels) * range.getLength(), range.getStart(), range.getEnd());
}

juce::String FieldFloor::timeText (double seconds)
{
    if (seconds < 1.0)
        return juce::String (juce::roundToInt (seconds * 1000.0)) + " ms";
    const double tenths = std::round (seconds * 10.0) / 10.0;
    return (std::abs (tenths - std::round (tenths)) < 1.0e-9 ? juce::String (static_cast<int> (std::round (tenths))) : juce::String (tenths, 1)) + " s";
}

} // namespace plugkit::ui
