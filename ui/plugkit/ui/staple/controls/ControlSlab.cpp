// New in plugkit, lifted from gate1's plugin/Body.cpp (gate1 at bb30112) and delay1's plugin/Controls.cpp (delay1 at
// 7ada278).
#include "plugkit/ui/staple/LookAndFeel.h"
#include "ControlSlab.h"

#include "../Painting.h"
#include "../Tokens.h"

#include <algorithm>
#include <cmath>

namespace staple
{

namespace colour = tokens::colour;
namespace size = tokens::size;

namespace
{
// The bell's spread, as a share of the width.
using tokens::bandPanel::bellSigma;

// How far the bell rises above the slab's top at x, on a slab w wide: a Gaussian centred on the slab, sigma wide.
float bellRise (float x, float w, float sigma)
{
    const float d = x - w / 2.0f;
    return static_cast<float> (ControlSlab::bell) * std::exp (-d * d / (2.0f * sigma * sigma));
}
} // namespace

ControlSlab::ControlSlab (Shape s) : shape (s)
{
    setName ("Controls");
    setInterceptsMouseClicks (false, false);
}

juce::Rectangle<int> ControlSlab::floatingBounds (juce::Rectangle<int> area, int contentWidth, int contentHeight)
{
    const int width = std::min (contentWidth + 2 * paddingSide, area.getWidth());
    return area.withSizeKeepingCentre (width, bell + paddingTop + contentHeight + paddingBottom).withBottomY (area.getBottom());
}

void ControlSlab::setDividers (std::vector<juce::Rectangle<int>> lines)
{
    dividers = std::move (lines);
    repaint();
}

void ControlSlab::resized()
{
    const float w = static_cast<float> (getWidth()), h = static_cast<float> (getHeight());
    slab.clear();
    if (shape == Shape::flat)
    {
        slab.addRoundedRectangle (getLocalBounds().toFloat(), size::r3);
        return;
    }
    const float top = bell, r = size::r3, sigma = bellSigma * w;
    const auto bellAt = [&] (float x) { return top - bellRise (x, w, sigma); };
    slab.startNewSubPath (0.0f, top + r);
    slab.quadraticTo (0.0f, top, r, top);
    for (float x = r; x <= w - r; x += 2.0f)
        slab.lineTo (x, bellAt (x));
    slab.lineTo (w - r, top);
    slab.quadraticTo (w, top, w, top + r);
    slab.lineTo (w, h - r);
    slab.quadraticTo (w, h, w - r, h);
    slab.lineTo (r, h);
    slab.quadraticTo (0.0f, h, 0.0f, h - r);
    slab.closeSubPath();
}

void ControlSlab::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto tint = LookAndFeel::accent (*this, colour::curveMain);
    const bool curved = shape == Shape::bell;
    const auto washTop = curved ? tokens::bandPanel::washTop : tokens::controls::slabWashTop;
    const auto washMid = curved ? tokens::bandPanel::washMid : tokens::controls::slabWashMid;
    g.setColour (LookAndFeel::surface (*this, curved ? colour::raised : colour::dialog).withAlpha (1.0f));
    g.fillPath (slab);
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (slab);
        const juce::Point<float> top { bounds.getCentreX(), 0.0f };
        const float rx = 0.55f * bounds.getWidth(), ry = 1.2f * bounds.getHeight();
        fillSquashedRadial (g, { top.x - rx, 0.0f, 2.0f * rx, ry }, top, rx, ry / rx, tint.withAlpha (washTop),
                            std::pair { 0.55, tint.withAlpha (washMid) });
    }
    // The hairline along the top edge (and its bell), 0 at both ends and brightest at the centre.
    const float w = bounds.getWidth();
    juce::ColourGradient line (tint.withAlpha (0.0f), 0.0f, 0.0f, tint.withAlpha (0.0f), w, 0.0f, false);
    line.addColour (0.5, tint.withAlpha (curved ? tokens::bandPanel::hairlineAlpha : tokens::controls::slabHairline));
    if (shape == Shape::bell)
    {
        juce::Path edge;
        const float sigma = bellSigma * w;
        for (int i = 0; i <= static_cast<int> (w / 2.0f); ++i)
        {
            const float x = 2.0f * static_cast<float> (i);
            const float y = static_cast<float> (bell) - bellRise (x, w, sigma) + 0.5f;
            if (i == 0)
                edge.startNewSubPath (x, y);
            else
                edge.lineTo (x, y);
        }
        g.setGradientFill (line);
        g.strokePath (edge, juce::PathStrokeType (1.0f));
    }
    else
    {
        g.setGradientFill (line);
        g.fillRect (juce::Rectangle<float> (size::r3, 0.0f, w - 2.0f * size::r3, 1.0f));
        g.setColour (colour::line1);
        g.drawRoundedRectangle (bounds.reduced (0.5f), size::r3, 1.0f);
    }
    g.setColour (colour::fill2);
    for (const auto& d : dividers)
        g.fillRect (d);
}

} // namespace staple
