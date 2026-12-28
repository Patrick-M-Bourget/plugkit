// New in plugkit, lifted from comp1's plugin/CachedGradientFill.cpp (comp1 at 754016a): see CachedGradientFill.h.

#include "plugkit/ui/display/CachedGradientFill.h"

#include "plugkit/ui/staple/CachedLayer.h"

#include <cmath>

namespace plugkit::ui::display
{

namespace
{
// The tile's width in device pixels: every column of a vertical gradient is the same, so the tile is drawn side by side
// across the path; wide enough that its draws are few.
constexpr int tileWidth = 256;
} // namespace

void CachedGradientFill::fill (juce::Graphics& g, const juce::Path& path, juce::Colour top, juce::Colour bottom, float height, juce::Point<float> origin,
                               float startY)
{
    fill (g, path, juce::ColourGradient::vertical (top, startY, bottom, height), origin);
}

void CachedGradientFill::fill (juce::Graphics& g, const juce::Path& path, const juce::ColourGradient& gradient, juce::Point<float> origin)
{
    const auto height = gradient.point2.y;
    const auto scale = staple::imageScaleFor (g, origin);
    const int rows = scale ? static_cast<int> (std::ceil (height * *scale)) : 0;
    // The software renderer already limits a gradient to the dirty pixels.
    // Avoid setting up every tile for a narrow partial repaint.
    const bool software = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
    if (! scale || rows <= 0 || gradient.isRadial || ! juce::exactlyEqual (gradient.point1.x, gradient.point2.x)
        || (software && ! g.getClipBounds().contains (path.getBounds().getSmallestIntegerContainer())))
    {
        g.setGradientFill (gradient);
        g.fillPath (path);
        return;
    }
    // The tile is drawn by g's renderer: JUCE's software renderer and the platform's work a gradient's colours out
    // differently.
    if (! tile.isValid() || gradient != tileGradient || ! juce::exactlyEqual (*scale, tileScale) || software != tileSoftware)
    {
        tileGradient = gradient;
        tileScale = *scale;
        tileSoftware = software;
        tile = software ? juce::Image (juce::Image::ARGB, tileWidth, rows, true, juce::SoftwareImageType())
                        : juce::Image (juce::Image::ARGB, tileWidth, rows, true, juce::NativeImageType());
        juce::Graphics into (tile);
        into.addTransform (juce::AffineTransform::scale (*scale));
        into.setGradientFill (gradient);
        into.fillRect (juce::Rectangle<float> (static_cast<float> (tileWidth) / *scale, static_cast<float> (rows) / *scale));
    }
    // The tile drawn back pixel for pixel side by side across the path, inside it.
    const auto device = staple::devicePixelsOf (path.getBounds(), *scale);
    const juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (path);
    for (int x = device.getX(); x < device.getRight(); x += tileWidth)
        staple::drawBackAtDevicePixels (g, tile, { x, 0, tileWidth, rows }, *scale);
}

} // namespace plugkit::ui::display
