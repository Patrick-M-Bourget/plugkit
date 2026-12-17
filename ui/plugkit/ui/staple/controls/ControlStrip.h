#pragma once

// New in plugkit for the refined look (after FabFilter Pro-R 2's control strip, measured 2026-12-14): reverb1's strip.

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// A soft highlight behind the controls fades into the window on all sides.
// A wheel can lift the middle into a bulge over the display. The bulge alone
// gets a lit edge. The strip paints behind the controls and lets clicks through.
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
