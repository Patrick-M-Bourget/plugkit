#pragma once

// Copied from eq1's plugin/DetectionRangeBar.h (eq1 at 9f171ae), in namespace staple, without what ties it to eq1's
// Bands (which Band it shows, its parameters, when it shows and where the Band panel puts it); listed in eq1#231.

#include "../../KeyboardSlider.h"
#include "../../display/DisplayGeometry.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <utility>

namespace staple
{

// What a RangeBar's own edits keep its limits within.
struct RangeBarLimits
{
    double lowest = 20.0, highest = 20000.0, minimumRatio = 1.25;
};

// A Frequency range set on a display, as a bar across it (eq1's Detection Range bar, HANDOFF.md §5.5): a line across the
// display, the range as a segment in its colour between two pill handles on the display's Frequency axis, their
// Frequencies above them, and a faint column of its colour rising from it (tokens::rangeBar).
//
// Dragging a handle sets the low or high limit; dragging the segment moves both by the same Frequency ratio; left and
// right on a focused handle nudge it 1/6 octave. Each drag, press or held key is one undo step, and keeps the low limit at
// most the high one / minimumRatio, both within lowest to highest. Its owner attaches the limits' parameters to
// lowHandle() and highHandle(), sets its colour and title, places it (boundsAbove) and shows it.
class RangeBar : public juce::Component
{
public:
    using Limits = RangeBarLimits;

    // The handles' names ("Detection Low", "Detection High") and the segment's ("Detection Range").
    RangeBar (const juce::String& lowName, const juce::String& highName, const juce::String& rangeName, Limits limits = {});
    ~RangeBar() override;

    // The low limit as the bar's own edits keep it: within lowest and high / minimumRatio; the high limit within
    // low x minimumRatio and highest.
    static double clampLow (double low, double high, const Limits& limits = {});
    static double clampHigh (double high, double low, const Limits& limits = {});
    // Both moved by ratio, kept within lowest to highest without changing their ratio.
    static std::pair<double, double> moved (double low, double high, double ratio, const Limits& limits = {});

    // The display's Frequency axis, by default plugkit's DisplayGeometry's.
    void setAxis (double lowestFrequency, double highestFrequency);
    // Where a Frequency is on the bar, and the reverse, on the display's axis.
    float xOf (double frequency) const;
    double frequencyAt (float x) const;
    // The y of the line, the handles and the segment.
    float lineY() const;
    // Its bounds over display, its line at lineY in the bar's parent: as wide as the display, from columnHeight above the
    // line to below its handles.
    static juce::Rectangle<int> boundsAbove (juce::Rectangle<int> display, int lineY);

    class Handle;
    class Segment;
    plugkit::ui::KeyboardSlider& lowHandle();
    plugkit::ui::KeyboardSlider& highHandle();

    // Its colour (the segment's and the column's), and what a screen reader calls the segment ("Band 4 Detection Range").
    void setRangeColour (juce::Colour colour);
    void setRangeTitle (const juce::String& title);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void place();

    const Limits limits;
    plugkit::ui::display::DisplayGeometry axis;
    juce::Colour rangeColour;
    std::unique_ptr<Handle> low, high;
    std::unique_ptr<Segment> segment;
};

// One limit's pill handle: a slider for the keyboard and screen readers, titled as its owner describes it.
class RangeBar::Handle final : public plugkit::ui::KeyboardSlider
{
public:
    Handle (RangeBar& bar, const juce::String& name, bool isLow);

    bool keyPressed (const juce::KeyPress& key) override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

private:
    RangeBar& bar;
    bool isLow;
    std::unique_ptr<ScopedDragNotification> gesture;
};

// The segment between the handles: dragged, it moves both. Read with its title and its limits ("120 Hz – 4.50 kHz").
class RangeBar::Segment final : public juce::Component
{
public:
    Segment (RangeBar& bar, const juce::String& name);

    juce::String valueText() const;
    juce::Colour colour;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    RangeBar& bar;
    double startFrequency = 0.0, startLow = 0.0, startHigh = 0.0;
    std::unique_ptr<juce::Slider::ScopedDragNotification> lowGesture, highGesture;
};

} // namespace staple
