#pragma once

// New in plugkit, lifted from delay1's plugin/Visualizer.cpp (delay1 at 923bc0d): its Field view's floor (the
// perspective, the grid, the depth marks, the input puck, the Width arrows with L and R) and the mapping of time and pan
// onto it, without the echoes delay1 draws on it. Its depth marks take any label (delay1's "2× 1/4", or a time in ms and
// s from timeText); the Width arrows' drag is a function of its own, where delay1 wrote the parameter itself.

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace plugkit::ui
{

// The Field: a stereo floor in perspective that a time effect's view (TimeEffectView) fills with its own sound, delay1
// with its echoes and reverb1 with its early reflections and its tail's haze. The floor runs from your input at its front
// centre back to a horizon near the view's top; a place on it is a depth (0 at the front, growing farther, drawn smaller
// by scaleOf) and a pan (-1 left to 1 right at the front, the floor's lines running out to ±3). A time after the input
// stands at a depth in proportion to it (setTimeScale), so a plugin lays out its sound with point (depthOf (seconds),
// pan) and paints it there, at scaleOf the size it would be at the front.
//
// It paints, back to front as a view calls them: the grid (lines into the distance, the centre one brighter), depth
// marks (a line across the floor at a depth, labelled at its right end), your input as a puck at the front that grows
// with its level, and the Width arrows at the floor's two edges with the Width readout and the L and R corners. A plugin
// puts its Width handle on each arrow (TimeEffectView::Handle, at widthArrow with widthGrab), dragged outwards wider by
// widthDraggedBy.
class FieldFloor
{
public:
    // Laid out in a view's bounds (its local bounds).
    void setArea (juce::Rectangle<float> viewBounds);
    juce::Rectangle<float> area() const { return bounds; }

    // A time's depth: unitSeconds after the input stands unitDepth deep (delay1's first echo's span, 0.6 deep), and
    // others in proportion.
    void setTimeScale (double unitSeconds, double unitDepth);
    double depthOf (double seconds) const;

    // How large something depth deep is drawn, against the front: 1 / (1 + depth).
    static double scaleOf (double depth);
    // The point on the floor depth deep at pan (-1 left to 1 right at the front).
    juce::Point<float> point (double depth, double pan) const;
    // The scale (as scaleOf gives it) at a height y on the floor: 0 on the horizon, 1 at the front, beyond either off it.
    float scaleAt (float y) const;

    // Your input's puck at the front centre, and its radius at a level in dBFS (18 px, growing to 30 at 0 dBFS).
    juce::Point<float> inputPoint() const;
    static float inputRadius (double inputDb);
    // The Width arrows at the floor's left and right edges, and the area round each that takes a press.
    juce::Point<float> widthArrow (bool right) const;
    juce::Rectangle<float> widthGrab (bool right) const;

    // One depth mark: a line across the floor depth deep, labelled text.
    struct Mark
    {
        double depth = 0.0;
        juce::String text;
    };

    void paintGrid (juce::Graphics& g) const;
    // The marks, nearest first, until one is too far to read (scale under faintestScale). A label is left out where it
    // would crowd the one before it, or lie across keepClearOfY (a handle's pill there).
    void paintDepthMarks (juce::Graphics& g, const std::vector<Mark>& marks, std::optional<float> keepClearOfY = {}) const;
    // The puck, and "your input" under it at hints (the view's TimeEffectView::hintAlpha; whole by default).
    void paintInput (juce::Graphics& g, double inputDb, float hints = 1.0f) const;
    // The Width arrows, lit where their handles are, in accent; the readout ("Width 100%") over the left one; L and R.
    // Pass an empty readout when the view places its own value at the active handle.
    // At rest the arrows, the readout and L and R show at hints (TimeEffectView::hintAlpha; whole by default); a lit
    // arrow shows whole.
    void paintWidth (juce::Graphics& g, const juce::String& readout, bool leftLit, bool rightLit, juce::Colour accent,
                     float hints = 1.0f) const;

    // Where a Width arrow's drag of pixels to the right (fine while Shift is held, a quarter as far) takes Width from
    // from: outwards wider, by the whole range over throwPixels, within it.
    static double widthDraggedBy (double from, float pixels, bool fine, bool rightArrow, juce::Range<double> range, float throwPixels);

    // A time as a depth mark reads it: "50 ms", "250 ms", "1 s", "1.5 s".
    static juce::String timeText (double seconds);

    // How deep the floor's lines run, and the smallest scale a mark or the sound on it is drawn at.
    static constexpr double farDepth = 14.0, faintestScale = 0.12;
    // The floor's bottom margin, the horizon's place (a share of the height, and px below it), the pan the floor's
    // half-width stands for at the front (as a share of its width), and the arrows' inset from the edges and the bottom.
    static constexpr float bottomMargin = 8.0f, horizonShare = 0.04f, horizonDrop = 30.0f, panShare = 0.46f, arrowInset = 120.0f,
                           arrowRise = 30.0f;

private:
    float horizon() const;
    juce::Rectangle<float> floor() const;

    juce::Rectangle<float> bounds;
    double unitSeconds = 1.0, unitDepth = 1.0;
};

} // namespace plugkit::ui
