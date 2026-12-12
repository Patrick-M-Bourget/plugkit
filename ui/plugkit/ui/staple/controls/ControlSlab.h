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
// (delay1). It only paints, and lets every click through to the controls on it and the display around it.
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

private:
    Shape shape;
    juce::Path slab;
    std::vector<juce::Rectangle<int>> dividers;
};

} // namespace staple
