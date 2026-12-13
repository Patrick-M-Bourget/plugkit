#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, in gate1's look, with delay1's flat shape beside
// gate1's bell.

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace staple
{

// The floating slab a plugin's controls sit on (eq1's Band panel, in curveMain): raised, with a wash from the top centre
// and a hairline along the top, brightest at the centre, and hairlines between the groups. Shaped with a bell rising
// from the centre of its top edge into the display above it (gate1), or flat: a rounded card with a faint edge
// (delay1's, from before the suite's standard). It only paints, and lets every click through to the controls on it and
// the display around it.
//
// The suite's standard (Pat, Dec 13: eq1's floating shape, lighter than a strip across the window) is the bell slab
// floating: centred along the bottom of the body, as wide as its controls and never the window's width, over the
// display, which runs on behind the bell and dissolves at its edges (floatingBounds, displayBottom). Opening an
// advanced row makes it taller, growing up over the display, and only as much wider as that row needs.
class ControlSlab final : public juce::Component
{
public:
    enum class Shape
    {
        bell,
        flat,
    };

    explicit ControlSlab (Shape shape = Shape::bell);

    void setDividers (std::vector<juce::Rectangle<int>> lines);
    void resized() override;
    void paint (juce::Graphics& g) override;

    // The bell's height over the slab's top (a bell slab's controls start under it), and the padding inside the slab.
    static constexpr int bell = 22, paddingTop = 16, paddingSide = 26, paddingBottom = 14;
    // How far the controls start from the component's top.
    int bellHeight() const { return shape == Shape::bell ? bell : 0; }

    // How far the display above runs down behind a floating slab, past the bell's foot (gate1's graph under the bell).
    static constexpr int underBell = 34;
    // A floating bell slab's bounds in area: contentWidth and contentHeight are its controls' (inside the padding),
    // centred across area and sitting on its bottom; no wider than area.
    static juce::Rectangle<int> floatingBounds (juce::Rectangle<int> area, int contentWidth, int contentHeight);
    // Where the display above a floating slab at slabBounds ends: underBell past the bell's foot.
    static int displayBottom (juce::Rectangle<int> slabBounds) { return slabBounds.getY() + bell + underBell; }
    // How much of that display's bottom a floating slab covers, from the bell's top down to displayBottom. Give it to the
    // display (TimeEffectView::setCoveredBottom) so its labels, readouts and the front of a floor stay in the open area
    // above the slab; only the picture runs on behind the bell.
    static constexpr int coveredDisplay = bell + underBell;
    // The area inside a floating slab at slabBounds that its controls take (under the bell, inside the padding).
    static juce::Rectangle<int> contentArea (juce::Rectangle<int> slabBounds)
    {
        return slabBounds.withTrimmedTop (bell + paddingTop).withTrimmedBottom (paddingBottom).reduced (paddingSide, 0);
    }

private:
    Shape shape;
    juce::Path slab;
    std::vector<juce::Rectangle<int>> dividers;
};

} // namespace staple
