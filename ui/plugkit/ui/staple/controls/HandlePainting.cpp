// Moved from comp1's plugin/HandlePainting.cpp (comp1 at fb13add), in namespace staple::handles.

#include "HandlePainting.h"

#include "../Light.h"
#include "../Painting.h"
#include "../Tokens.h"

#include <algorithm>

namespace staple::handles
{

namespace colour = tokens::colour;

void paint (juce::Graphics& g, juce::Point<float> centre, const Look& look)
{
    const auto disc = juce::Rectangle<float> (2.0f * look.radius, 2.0f * look.radius).withCentre (centre);
    // Lit only while hovered, so an unhovered disc is curve-main exactly.
    const auto fill = look.hovered ? lit (colour::curveMain, true, false) : colour::curveMain;
    g.setColour (fill.withMultipliedAlpha (look.alpha));
    g.fillEllipse (disc);
    g.setColour ((look.selected ? colour::handleSelectedRing : colour::handleRing).withMultipliedAlpha (look.alpha));
    g.drawEllipse (disc, ringWidth);
}

void paintReadout (juce::Graphics& g, juce::Point<float> centre, float radius, float areaWidth, const juce::String& title,
                   const juce::String& value)
{
    const float width = readoutCardWidth (title, value);
    const auto height = static_cast<float> (readoutCard::height);
    auto card = juce::Rectangle<float> (width, height).withCentre (centre.translated (0.0f, -(radius + readoutGap + height / 2.0f)));
    if (card.getY() < 0.0f)
        card.setY (centre.y + radius + readoutGap);
    card.setX (std::clamp (card.getX(), 0.0f, std::max (0.0f, areaWidth - width)));
    drawReadoutCard (g, card, title, value);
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

} // namespace staple::handles
