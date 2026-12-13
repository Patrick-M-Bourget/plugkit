#pragma once

// New in plugkit, lifted from comp1's plugin/DisplayFades.h (comp1 at 754016a): the edge fades are the design system's
// display fades by default, and a display can pass its own, where comp1 fixes them.

#include "plugkit/ui/display/EdgeFadeLayer.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui::display
{

// A display's edges, which dissolve into the window's background over its edge fades: what each of a display's graphs
// paints over its content. The fades are made again only when the graph's size, its place in the window or the scale
// it is drawn at changes.
class DisplayFades
{
public:
    // The design system's display fades (plugkit's Staple design-system README.md, "The display").
    static constexpr EdgeFades designFades { .top = 18.0f, .bottom = 84.0f, .left = 36.0f, .right = 56.0f };

    explicit DisplayFades (EdgeFades edgeFades = designFades) : edges (edgeFades) {}

    // Paints the fades over graph, from the window's background behind it; nothing while it isn't in a window.
    void paint (juce::Graphics& g, const juce::Component& graph);
    // The same over area only, in graph's coordinates: for a graph whose labels sit round its plot, outside the fades
    // (the Peak History Graph's).
    void paint (juce::Graphics& g, const juce::Component& graph, juce::Rectangle<int> area);
    // Where graph's top left is in the window the editor shell draws the background over (the origin CachedLabels and
    // CachedGradientFill take); 0, 0 while it isn't in one.
    static juce::Point<float> originInWindow (const juce::Component& graph);

private:
    EdgeFades edges;
    EdgeFadeOverlay fades;
    juce::Rectangle<float> madeFor;
};

} // namespace plugkit::ui::display
