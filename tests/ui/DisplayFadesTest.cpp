// DisplayFades: a display's edges dissolve into the window's background over its edge fades.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/display/DisplayFades.h"

#include <catch2/catch_test_macros.hpp>

namespace
{

using plugkit::ui::display::DisplayFades;
using plugkit::ui::display::EdgeFades;

constexpr int graphWidth = 400, graphHeight = 300;
const juce::Colour content { 0xFFFF00FF };

// An editor holding the window the editor shell draws the background over, and in it a graph at (40, 30).
struct Editor final : juce::AudioProcessorEditor
{
    explicit Editor (plugkit::test::TestProcessor& p) : juce::AudioProcessorEditor (p)
    {
        addAndMakeVisible (window);
        window.addAndMakeVisible (graph);
        setSize (600, 400);
        window.setBounds (getLocalBounds());
        graph.setBounds (40, 30, graphWidth, graphHeight);
    }
    juce::Component window, graph;
};

// The graph's content, a flat colour, with fades painted over it.
juce::Image painted (DisplayFades& fades, const juce::Component& graph)
{
    return harness::paintImage (graphWidth, graphHeight, [&] (juce::Graphics& g) {
        g.fillAll (content);
        fades.paint (g, graph);
    });
}

} // namespace

TEST_CASE ("Display fades dissolve a graph's edges into the window's background and leave its middle as it is")
{
    juce::ScopedJuceInitialiser_GUI juce;
    plugkit::test::TestProcessor processor;
    Editor editor (processor);
    CHECK (DisplayFades::originInWindow (editor.graph) == juce::Point<float> (40.0f, 30.0f));

    DisplayFades fades;
    const auto image = painted (fades, editor.graph);
    // The middle, past every fade, is the content.
    CHECK (image.getPixelAt (graphWidth / 2, graphHeight / 2) == content);
    // Each edge's outermost pixels are the window's background, not the content; a fade's inner end is the content.
    for (const auto edge : { juce::Point<int> (graphWidth / 2, 0), juce::Point<int> (graphWidth / 2, graphHeight - 1),
                             juce::Point<int> (0, graphHeight / 2), juce::Point<int> (graphWidth - 1, graphHeight / 2) })
    {
        CAPTURE (edge.x, edge.y);
        CHECK (image.getPixelAt (edge.x, edge.y) != content);
    }
    CHECK (image.getPixelAt (graphWidth / 2, static_cast<int> (DisplayFades::designFades.top) + 1) == content);
    CHECK (image.getPixelAt (static_cast<int> (DisplayFades::designFades.left) + 1, graphHeight / 2) == content);
}

TEST_CASE ("Display fades reach as far as the fades a display passes, and paint nothing outside a window")
{
    juce::ScopedJuceInitialiser_GUI juce;
    plugkit::test::TestProcessor processor;
    Editor editor (processor);

    // Only the top fades, 60 px in: the other edges are the content, and the top is faded past the design's 18 px.
    DisplayFades topOnly (EdgeFades { .top = 60.0f });
    const auto image = painted (topOnly, editor.graph);
    CHECK (image.getPixelAt (graphWidth / 2, graphHeight - 1) == content);
    CHECK (image.getPixelAt (0, graphHeight / 2) == content);
    CHECK (image.getPixelAt (graphWidth - 1, graphHeight / 2) == content);
    CHECK (image.getPixelAt (graphWidth / 2, 30) != content);

    // A graph in no window: nothing painted, and its origin is 0, 0.
    juce::Component loose;
    loose.setBounds (5, 5, graphWidth, graphHeight);
    DisplayFades fades;
    const auto alone = painted (fades, loose);
    CHECK (DisplayFades::originInWindow (loose) == juce::Point<float>());
    for (const auto at : { juce::Point<int> (0, 0), juce::Point<int> (graphWidth / 2, 0), juce::Point<int> (graphWidth - 1, graphHeight - 1) })
        CHECK (alone.getPixelAt (at.x, at.y) == content);
}
