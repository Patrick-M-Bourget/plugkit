#include "ControlStrip.h"

#include "../Tokens.h"
#include "../Painting.h"
#include "../LookAndFeel.h"

#include <cmath>

namespace staple
{

namespace colour = tokens::colour;
namespace strip = tokens::strip;

ControlStrip::ControlStrip()
{
    setInterceptsMouseClicks (false, false);
    setOpaque (false);
}

int ControlStrip::bulgeHeightFor (float wheelDiameter)
{
    return static_cast<int> (std::ceil (wheelDiameter * strip::bulgeHeight));
}

juce::Rectangle<int> ControlStrip::bounds (juce::Rectangle<int> area, int height, float wheelDiameter)
{
    const int over = bulgeHeightFor (wheelDiameter);
    return area.withTop (area.getBottom() - height - over);
}

void ControlStrip::setBulge (float centreX, float wheelDiameter)
{
    bulgeCentre = centreX;
    bulgeHalfWidth = wheelDiameter * strip::bulgeHalf;
    bulgeTall = wheelDiameter > 0.0f ? static_cast<float> (bulgeHeightFor (wheelDiameter)) : 0.0f;
    repaint();
}

juce::Path ControlStrip::topEdge() const
{
    // The line sits bulgeTall down from the top; the bulge rises to the top round bulgeCentre, as two smooth S-curves.
    const float line = bulgeTall, w = static_cast<float> (getWidth());
    juce::Path edge;
    edge.startNewSubPath (0.0f, line);
    if (bulgeTall > 0.0f)
    {
        const float l = bulgeCentre - bulgeHalfWidth, r = bulgeCentre + bulgeHalfWidth;
        const float pull = bulgeHalfWidth * 0.484f, tuck = bulgeHalfWidth * 0.445f; // the canvas's 150 and 138 of 310
        edge.lineTo (l, line);
        edge.cubicTo (l + pull, line, bulgeCentre - tuck, 0.0f, bulgeCentre, 0.0f);
        edge.cubicTo (bulgeCentre + tuck, 0.0f, r - pull, line, r, line);
    }
    edge.lineTo (w, line);
    return edge;
}

void ControlStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto edge = topEdge();
    juce::Path ground (edge);
    ground.lineTo (bounds.getRight(), bounds.getBottom());
    ground.lineTo (0.0f, bounds.getBottom());
    ground.closeSubPath();
    if (bounds.isEmpty()) return;
    // Let the window show through at the ends and below the controls.
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (ground);
        const auto row = bounds.withTop (bulgeTall);
        if (! row.isEmpty())
            fillSquashedRadial (g, row, row.getCentre(), row.getWidth() * 0.5f, row.getHeight() / row.getWidth(),
                                LookAndFeel::surface (*this, colour::refinedFaceTop).withAlpha (0.34f));
    }

    if (bulgeTall > 0.0f)
    {
        // A soft pool under the bulge, brightest just below the line.
        const auto pool = juce::Rectangle<float> (bulgeHalfWidth * 2.2f, bulgeTall * 3.9f).withCentre ({ bulgeCentre, bulgeTall * 2.1f });
        juce::ColourGradient poolFill (colour::bulgeFill.withAlpha (0.85f), bulgeCentre, pool.getY() + pool.getHeight() * 0.3f,
                                       colour::bg0.withAlpha (0.0f), bulgeCentre, pool.getBottom(), true);
        poolFill.addColour (0.6, colour::bulgeFill.darker (0.4f).withAlpha (0.45f));
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (ground);
            g.setGradientFill (poolFill);
            g.fillEllipse (pool);
        }
        // The bulge's own fill, between its edge and the line.
        juce::Path hump;
        hump.startNewSubPath (bulgeCentre - bulgeHalfWidth, bulgeTall);
        const float pull = bulgeHalfWidth * 0.484f, tuck = bulgeHalfWidth * 0.445f;
        hump.cubicTo (bulgeCentre - bulgeHalfWidth + pull, bulgeTall, bulgeCentre - tuck, 0.0f, bulgeCentre, 0.0f);
        hump.cubicTo (bulgeCentre + tuck, 0.0f, bulgeCentre + bulgeHalfWidth - pull, bulgeTall, bulgeCentre + bulgeHalfWidth, bulgeTall);
        hump.closeSubPath();
        g.setColour (colour::bulgeFill.withAlpha (0.85f));
        g.fillPath (hump);
    }

    // Only the wheel needs an edge. Its highlight dies away on both sides.
    if (bulgeTall > 0.0f)
    {
        const float reach = bulgeHalfWidth / strip::bulgeHalf * strip::edgeReach;
        const auto lineTint = LookAndFeel::accent (*this, colour::structureLine);
        juce::ColourGradient fade (lineTint.withAlpha (0.0f), bulgeCentre - reach, 0.0f,
                                   lineTint.withAlpha (0.0f), bulgeCentre + reach, 0.0f, false);
        fade.addColour (0.25, lineTint);
        fade.addColour (0.75, lineTint);
        const auto glow = [&] (float width, float alpha) {
            auto lit = fade;
            for (int i = 0; i < lit.getNumColours(); ++i)
                lit.setColour (i, LookAndFeel::accent (*this, colour::structureLit).withAlpha (lit.getColour (i).getFloatAlpha() * alpha));
            g.setGradientFill (lit);
            g.strokePath (edge, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        glow (8.0f, 0.06f);
        glow (4.0f, 0.14f);
        g.setGradientFill (fade);
        g.strokePath (edge, juce::PathStrokeType (strip::bulgeEdge, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace staple
