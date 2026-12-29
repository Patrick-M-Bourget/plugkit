// The control handle, moved from comp1's plugin/HandlePainting.cpp (comp1 at fb13add), in namespace staple::handles, and
// drawn in eq1's recipe since Pat's Dec 13 pick. The point and range handles copied from eq1's plugin/display/HandlesLayer.cpp (eq1 at 9f171ae), listed in eq1#231.

#include "HandlePainting.h"

#include "../Fonts.h"
#include "../Light.h"
#include "../Painting.h"
#include "../Tokens.h"

#include <algorithm>

namespace staple::handles
{

namespace colour = tokens::colour;

namespace
{
// The point handle's look painted at centre, its shadow drawn by shadow (from a SoftShadowCache, or directly).
template <typename DrawShadow>
void paintPointLook (juce::Graphics& g, juce::Point<float> centre, const PointStyle& style, juce::Colour handleColour, DrawShadow&& shadow)
{
    namespace handle = tokens::handle;
    const float r = style.diameter / 2.0f;
    const auto circle = juce::Rectangle<float> (style.diameter, style.diameter).withCentre (centre);
    // The shadow and the glow are stacked translucent circles, with no blur.
    shadow (circle, r);
    // The glow, on the selected handles only, is drawn directly: from an image, its faint layers of colour round off
    // past what the screens allow.
    if (style.glowAlpha > 0.0f)
        drawSoftShadow (g, circle.expanded (1.0f), r + 1.0f, { handleColour.withAlpha (style.glowAlpha), static_cast<int> (handle::glow), {} });
    g.setColour (style.fill);
    g.fillEllipse (circle);
    // A centred white sheen, gone at 70 % of the radius.
    const auto sheen = colour::sheen.withAlpha (handle::sheenAlpha);
    g.setGradientFill (juce::ColourGradient (sheen, centre, sheen.withAlpha (0.0f), centre.translated (r * handle::sheenReach, 0.0f), true));
    g.fillEllipse (circle);
    g.setColour (style.ring);
    g.drawEllipse (circle.reduced (style.ringWidth / 2.0f), style.ringWidth);
}
} // namespace

void paint (juce::Graphics& g, juce::Point<float> centre, const Look& look)
{
    namespace handle = tokens::handle;
    // Off as far as alpha has fallen from 1 toward offAlpha.
    const float off = juce::jlimit (0.0f, 1.0f, (1.0f - look.alpha) / (1.0f - offAlpha));
    const auto tint = look.accent.isTransparent() ? colour::curveMain : look.accent;
    auto style = pointStyle ({ .selected = look.selected, .hover = look.hovered ? 1.0f : 0.0f, .globalBypass = off }, tint,
                             colour::curveMainOff);
    // eq1's sizes, scaled from its 16 px handle to this one's radius.
    style.diameter *= 2.0f * look.radius / handle::diameter;
    paintPointLook (g, centre, style, tint,
                    [&g, &style] (juce::Rectangle<float> circle, float r) { drawSoftShadow (g, circle, r, style.shadow); });
}

float paintedReach (float radius)
{
    namespace handle = tokens::handle;
    const float selected = radius * handle::selectedDiameter / handle::diameter * handle::hoverScale;
    return selected + std::max (handle::glow, static_cast<float> (tokens::shadow::selectedHandle.radius)) + 1.0f;
}

void paintReadout (juce::Graphics& g, juce::Point<float> centre, float radius, float areaWidth, const juce::String& title,
                   const juce::String& value, const juce::Component* owner)
{
    const float width = readoutCardWidth (title, value);
    const auto height = static_cast<float> (readoutCard::height);
    auto card = juce::Rectangle<float> (width, height).withCentre (centre.translated (0.0f, -(radius + readoutGap + height / 2.0f)));
    if (card.getY() < 0.0f)
        card.setY (centre.y + radius + readoutGap);
    card.setX (std::clamp (card.getX(), 0.0f, std::max (0.0f, areaWidth - width)));
    drawReadoutCard (g, card, title, value, false, owner);
}

juce::Rectangle<float> readoutBeside (juce::Point<float> centre, float radius, juce::Rectangle<float> area, const juce::String& title,
                                      const juce::String& value)
{
    const float width = readoutCardWidth (title, value);
    const auto height = static_cast<float> (readoutCard::height);
    auto card = juce::Rectangle<float> (width, height).withCentre (centre).withX (centre.x + radius + readoutGap);
    if (card.getRight() > area.getRight())
        card.setX (centre.x - radius - readoutGap - width);
    card.setY (std::clamp (card.getY(), area.getY(), std::max (area.getY(), area.getBottom() - height)));
    return card;
}

void paintReadoutAt (juce::Graphics& g, juce::Rectangle<float> card, const juce::String& title, const juce::String& value)
{
    drawReadoutCard (g, card, title, value);
}

PointStyle pointStyle (const PointState& state, juce::Colour handleColour, juce::Colour bypassedColour)
{
    namespace handle = tokens::handle;
    // How far into the bypassed look: all the way when Bypassed, else as far as Global Bypass has faded.
    const float t = state.bypassed ? 1.0f : state.globalBypass;
    PointStyle style;
    const float scale = state.dragged || ! state.selected ? juce::jmap (state.dragged ? 1.0f : state.hover, 1.0f, handle::hoverScale) : 1.0f;
    style.diameter = (state.selected ? handle::selectedDiameter : handle::diameter) * scale;
    style.fill = handleColour.interpolatedWith (bypassedColour.withAlpha (handle::bypassedAlpha), t);
    if (state.selected)
    {
        style.ring = colour::handleSelectedRing.interpolatedWith (colour::handleSelectedRing.withAlpha (handle::bypassedRingAlpha), t);
        style.ringWidth = handle::selectedRing;
        style.glowAlpha = handle::glowAlpha * (1.0f - t);
        style.shadow = tokens::shadow::selectedHandle;
    }
    else
    {
        style.ring = colour::handleRing;
        style.ringWidth = handle::ring;
        style.shadow = tokens::shadow::handle;
    }
    return style;
}

void paintPoint (juce::Graphics& g, juce::Point<float> centre, const PointStyle& style, juce::Colour handleColour, SoftShadowCache& shadows,
                 juce::Point<float> origin)
{
    paintPointLook (g, centre, style, handleColour,
                    [&] (juce::Rectangle<float> circle, float r) { shadows.draw (g, origin, circle, r, style.shadow); });
}

void paintSoloCue (juce::Graphics& g, juce::Point<float> centre, float diameter)
{
    namespace handle = tokens::handle;
    namespace size = tokens::size;
    const float r = diameter / 2.0f + handle::soloRingOffset;
    g.setColour (colour::text1);
    g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (centre), handle::soloRing);
    const auto font = staple::font (size::fs1);
    const juce::String text ("Solo");
    const auto pill = juce::Rectangle<float> (static_cast<float> (textWidth (font, text)) + 8.0f, 14.0f).withCentre ({ centre.x, centre.y - r - 4.0f - 7.0f });
    g.setColour (colour::menu);
    g.fillRoundedRectangle (pill, size::r1);
    g.setColour (colour::text1);
    g.setFont (font);
    g.drawText (text, pill, juce::Justification::centred, false);
}

void paintRangeHandle (juce::Graphics& g, juce::Point<float> c, juce::Colour handleColour, float alpha)
{
    namespace size = tokens::dynamicRangeHandle;
    const float half = size::triangleWidth / 2.0f, offset = size::gap / 2.0f;
    juce::Path triangles;
    triangles.addTriangle (c.x, c.y - offset - size::triangleHeight, c.x + half, c.y - offset, c.x - half, c.y - offset);
    triangles.addTriangle (c.x, c.y + offset + size::triangleHeight, c.x + half, c.y + offset, c.x - half, c.y + offset);
    g.setColour (handleColour.withMultipliedAlpha (alpha));
    g.fillPath (triangles);
}

juce::Rectangle<float> rangeHandleArea (juce::Point<float> centre)
{
    return juce::Rectangle<float> (tokens::dynamicRangeHandle::width, tokens::dynamicRangeHandle::height).withCentre (centre);
}

} // namespace staple::handles
