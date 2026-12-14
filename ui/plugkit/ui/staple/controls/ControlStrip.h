#pragma once

// New in plugkit for the refined look (after FabFilter Pro-R 2's control strip, measured 2026-12-14): reverb1's strip.

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// The refined look's control strip, in place of a ControlSlab: no slab and no dividers, a full-width dark gradient along
// the bottom of the window under a faint navy line, which rises in a smooth bulge round the strip's wheel. The bulge's
// edge glows in colour::structureLit over a navy fill and a soft pool under it. The display above runs on behind the
// bulge, as it does behind a slab's bell (displayBottom, coveredDisplay). It only paints and lets every click through.
// Groups come from spacing (tokens::strip's pitches) and SectionTabs over them, not from dividers.
class ControlStrip final : public juce::Component
{
public:
    ControlStrip();

    // The bulge round a wheel wheelDiameter across centred at centreX (in the strip's coordinates); a diameter of 0
    // takes it away.
    void setBulge (float centreX, float wheelDiameter);
    float bulgeHeight() const { return bulgeTall; }
    // The bulge's outline from the strip's left edge to its right, along its top line.
    juce::Path topEdge() const;

    void paint (juce::Graphics& g) override;
    bool hitTest (int, int) override { return false; }

    // The strip's bounds in area: its full width, height tall (from the line to the bottom of area), with room above
    // for a bulge of wheelDiameter: the component reaches up over the display by the bulge's height.
    static juce::Rectangle<int> bounds (juce::Rectangle<int> area, int height, float wheelDiameter);
    // How tall a bulge round a wheel of wheelDiameter is.
    static int bulgeHeightFor (float wheelDiameter);
    // Where the display above a strip at stripBounds ends: the strip's line, under the bulge, so the picture runs on
    // behind the bulge; the display keeps its labels above the bulge's top (coveredDisplay).
    static int displayBottom (juce::Rectangle<int> stripBounds, float wheelDiameter)
    {
        return stripBounds.getY() + bulgeHeightFor (wheelDiameter);
    }
    static int coveredDisplay (float wheelDiameter) { return bulgeHeightFor (wheelDiameter); }

private:
    float bulgeCentre = 0.0f, bulgeHalfWidth = 0.0f, bulgeTall = 0.0f;
};

} // namespace staple
