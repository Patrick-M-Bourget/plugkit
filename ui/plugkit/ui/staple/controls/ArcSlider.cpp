// New in plugkit (plugkit#368): a control drawn only as an arc.

#include "ArcSlider.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"

#include <cmath>

namespace staple
{

namespace
{
float radiansOf (float degrees) { return juce::degreesToRadians (degrees); }

// The angle of position round centre, clockwise from 12 o'clock, in [0, 2 pi).
float clockAngleOf (juce::Point<float> position, juce::Point<float> centre)
{
    const float a = std::atan2 (position.x - centre.x, centre.y - position.y);
    return a < 0.0f ? a + juce::MathConstants<float>::twoPi : a;
}
} // namespace

ArcSlider::ArcSlider (float radius, float fromDeg, float toDeg, const juce::String& name)
    : Knob (2.0f * radius, name), from (fromDeg), to (toDeg)
{
    jassert (to > from && to - from < 360.0f);
    setArcColour (tokens::colour::curveMain);
}

void ArcSlider::setEndMarks (EndLabel lowest, EndLabel highest)
{
    lowestMark = std::move (lowest);
    highestMark = std::move (highest);
    repaint();
}

juce::Point<float> ArcSlider::endMarkCentre (bool low) const
{
    // Past the end along the circle, and out from it a little, so the mark reads as the end's.
    const float angle = radiansOf (low ? from : to) + (low ? -1.0f : 1.0f) * markGap / getRadius();
    return getFaceCentre().getPointOnCircumference (getRadius(), angle);
}

float ArcSlider::valueAngle() const
{
    const auto proportion = static_cast<float> (const_cast<ArcSlider*> (this)->valueToProportionOfLength (getValue()));
    return radiansOf (from + (to - from) * proportion);
}

bool ArcSlider::isOnArc (juce::Point<float> position) const
{
    const auto centre = getFaceCentre();
    if (std::abs (position.getDistanceFrom (centre) - getRadius()) > hitWidth / 2.0f)
        return false;
    // Within the arc's span, and a band's half width past each end. The angle lands in [lo, lo + 2 pi), so an arc
    // that starts at or below 0 o'clock (or past 360) is still read in its own frame.
    const float slack = hitWidth / 2.0f / getRadius();
    float angle = clockAngleOf (position, centre);
    const float lo = radiansOf (from) - slack, hi = radiansOf (to) + slack;
    while (angle < lo)
        angle += juce::MathConstants<float>::twoPi;
    while (angle >= lo + juce::MathConstants<float>::twoPi)
        angle -= juce::MathConstants<float>::twoPi;
    return angle <= hi;
}

int ArcSlider::idealSize() const
{
    float reach = getRadius() + glowWidth;
    for (const bool low : { true, false })
    {
        const auto offset = endMarkCentre (low) - getFaceCentre();
        reach = std::max ({ reach, std::abs (offset.x) + markWidth / 2.0f, std::abs (offset.y) + markHeight / 2.0f });
    }
    return static_cast<int> (std::ceil (2.0f * reach));
}

void ArcSlider::paint (juce::Graphics& g)
{
    if (! isEnabled())
        g.beginTransparencyLayer (tokens::motion::disabledAlpha);
    const auto centre = getFaceCentre();
    const float r = getRadius();
    const auto stroke = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };

    juce::Path whole;
    whole.addCentredArc (centre.x, centre.y, r, r, 0.0f, radiansOf (from), radiansOf (to), true);
    g.setColour (tokens::colour::text3.withMultipliedAlpha (0.5f));
    g.strokePath (whole, stroke (track));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, r, r, 0.0f, radiansOf (from), std::max (valueAngle(), radiansOf (from) + 0.02f), true);
    const auto accent = staple::LookAndFeel::accent (*this, getArcColour());
    const bool lit = isEnabled() && (hovered || isMouseButtonDown());
    if (lit)
    {
        g.setColour (accent.withMultipliedAlpha (0.18f));
        g.strokePath (value, stroke (glowWidth));
    }
    g.setColour (accent);
    g.strokePath (value, stroke (valueWidth));

    g.setFont (font (staple::tokens::size::arcEndpoint, Weight::medium).withExtraKerningFactor (0.06f));
    for (const bool low : { true, false })
    {
        const auto& mark = low ? lowestMark : highestMark;
        if (mark.isEmpty())
            continue;
        const auto area = juce::Rectangle<float> (markWidth, markHeight).withCentre (endMarkCentre (low));
        const auto colour = lit ? tokens::colour::text2 : tokens::colour::text3;
        if (mark.icon.has_value())
            drawIcon (g, *mark.icon, area.withSizeKeepingCentre (markHeight, markHeight), colour);
        else
        {
            g.setColour (colour);
            g.drawText (mark.text.toUpperCase(), area, juce::Justification::centred, false);
        }
    }
    if (! isEnabled())
        g.endTransparencyLayer();
}

bool ArcSlider::hitTest (int x, int y) { return isOnArc (juce::Point<int> (x, y).toFloat()); }

void ArcSlider::mouseEnter (const juce::MouseEvent& e)
{
    hovered = true;
    repaint();
    Knob::mouseEnter (e);
}

void ArcSlider::mouseExit (const juce::MouseEvent& e)
{
    hovered = false;
    repaint();
    Knob::mouseExit (e);
}

} // namespace staple
