#include "ControlStrip.h"
#include "../../EditorShell.h"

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
    // Leave room for the full 8 px glow above the stroke without moving the shoulders.
    const float crest = std::min (4.0f, bulgeTall * 0.5f);
    const float line = bulgeTall, w = static_cast<float> (getWidth());
    juce::Path edge;
    edge.startNewSubPath (0.0f, line);
    if (bulgeTall > 0.0f)
    {
        const float l = bulgeCentre - bulgeHalfWidth, r = bulgeCentre + bulgeHalfWidth;
        const float pull = bulgeHalfWidth * 0.484f, tuck = bulgeHalfWidth * 0.445f; // the canvas's 150 and 138 of 310
        edge.lineTo (l, line);
        edge.cubicTo (l + pull, line, bulgeCentre - tuck, crest, bulgeCentre, crest);
        edge.cubicTo (bulgeCentre + tuck, crest, r - pull, line, r, line);
    }
    edge.lineTo (w, line);
    return edge;
}

void ControlStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty()) return;
    // The raised edge and radial wash only reach the wheel's shoulders.
    // Leave room for half the widest stroke and antialiasing at fractional scales.
    const auto clip = g.getClipBounds().toFloat();
    constexpr float glowWidth = 8.0f, margin = glowWidth * 0.5f + 2.0f;
    const bool outsideWheel = clip.getRight() <= bulgeCentre - bulgeHalfWidth - margin
                              || clip.getX() >= bulgeCentre + bulgeHalfWidth + margin;
    if (outsideWheel && clip.getBottom() <= bulgeTall - margin)
        return;
    const auto edge = topEdge();
    juce::Path ground (edge);
    ground.lineTo (bounds.getRight(), bounds.getBottom());
    ground.lineTo (0.0f, bounds.getBottom());
    ground.closeSubPath();
    // Fade into the window itself. A live graph may extend behind the entire strip.
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (ground);
        if (auto* editor = findParentComponentOfClass<plugkit::ui::EditorShell>())
            editor->paintPanelBackground (g, *this);
        else
            g.fillAll (colour::bg0);
        const auto row = bounds.withTop (bulgeTall);
        if (! row.isEmpty())
            fillSquashedRadial (g, row, row.getCentre(), row.getWidth() * 0.5f, row.getHeight() / row.getWidth(),
                                LookAndFeel::surface (*this, colour::refinedFaceTop).withAlpha (0.34f));
    }

    if (bulgeTall > 0.0f && ! outsideWheel)
    {
        // A single wash crosses the baseline. A second fill ending there
        // would leave a horizontal seam across the wheel.
        const auto surface = LookAndFeel::surface (*this, colour::refinedFaceTop);
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (ground);
        fillSquashedRadial (g, bounds, { bulgeCentre, bulgeTall * 0.62f }, bulgeHalfWidth,
                            (bounds.getHeight() - bulgeTall * 0.62f) / bulgeHalfWidth, surface.withAlpha (0.86f));
    }

    // The horizontal glow extends beyond the shoulders but stops just below the baseline.
    if (bulgeTall > 0.0f && clip.getY() < bulgeTall + margin)
    {
        const float reach = bulgeHalfWidth / strip::bulgeHalf * strip::edgeReach;
        if (clip.getRight() <= bulgeCentre - reach - margin || clip.getX() >= bulgeCentre + reach + margin)
            return;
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
        glow (glowWidth, 0.06f);
        glow (4.0f, 0.14f);
        g.setGradientFill (fade);
        g.strokePath (edge, juce::PathStrokeType (strip::bulgeEdge, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

} // namespace staple
