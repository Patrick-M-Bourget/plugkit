#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at 07e2e62): its ThresholdLine and DepthLine (and, new, the
// CloseLine for a gate's Hysteresis), as sliders
// attached to any host parameter on any graph's dB scale, where gate1's read its own processor and LevelGraph::scaleDb,
// and a screen reader skipped them.

#include "plugkit/ui/KeyboardSlider.h"
#include "plugkit/ui/LevelGraph.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace plugkit::ui
{

// The Threshold Line: a level on a graph that runs 0 dB at its top to scaleDb down at its bottom (LevelGraph's scale by
// default), drawn across it and dragged up and down to set a host parameter in dB (a dynamics stage's Threshold), so the
// setting is made on the graph itself. Laid over the graph with the graph's bounds, it draws a curve-main line at the
// level across it, with a control handle handleInset from the right edge. While hovered, dragged or tabbed to the line
// lights and a value pill near its left edge reads its level ("−40.0 dB"); at rest the pill is hidden, as every value
// on a graph in the suite (Pat, 2026-12-13: values on a graph show only on hover or drag). Only the line (within
// grabDistance), the pill while it shows and the handle take the mouse, so a press anywhere else passes through to what
// lies under it.
//
// A press and its drag are one gesture, one undo step, moving the parameter by the graph's own dB per pixel (a quarter
// of that with Shift), stopping at the parameter's ends; the second press of a double-click returns it to its default.
// It is a KeyboardSlider: Tab reaches it, the arrow keys step it 1 dB (0.1 dB with Shift) while it has focus, a held key
// being one undo step, and a screen reader finds it as a slider titled and read as its parameter is.
//
// While the parameter is under the scale the line is not drawn and takes no mouse. A plugin that covers part of the
// graph (gate1's Timing inset in its corner) keeps the pill clear of that area: the pill moves to its right when the
// line passes through it.
//
// A plugin whose Threshold is written another way (comp1's, which a grab first takes out of Comp Follow) attaches the
// line itself: built with Attach::byOwner, the line takes the parameter's range, name and reading but writes nothing,
// and the owner attaches it as it does its knob (a juce::Slider::Listener sees each drag and arrow step as a gesture).
class ThresholdLine : public KeyboardSlider
{
public:
    // Who attaches the line to its parameter: the line itself, or its owner.
    enum class Attach
    {
        itself,
        byOwner,
    };

    // On threshold, in dB, on a graph whose scale reaches scaleDb down, attached as attach says; threshold must outlive
    // the line.
    explicit ThresholdLine (juce::RangedAudioParameter& threshold, double scaleDb = LevelGraph::scaleDb, Attach attach = Attach::itself);
    ~ThresholdLine() override;

    // Where the line is, as a share of the height down from the top, or nothing while the value is under the scale.
    std::optional<float> position() const;
    // The y the line is drawn at, kept inside the component.
    float lineY() const;
    // The pill that reads the value, in this component's coordinates, where it shows.
    juce::Rectangle<float> pillBounds() const;
    // Whether the pill shows (and the line is lit): while hovered, dragged or tabbed to (focusedByKeyboard).
    bool valueShown() const;
    // The handle's centre, in this component's coordinates.
    juce::Point<float> handleCentre() const;
    // An area the pill moves right of when the line passes through it, in this component's coordinates; an empty one
    // (the default) keeps it at the left.
    void keepPillClearOf (juce::Rectangle<float> area);

    double scaleDb() const { return scale; }

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    // Hover is kept here, as the Time-effect View's handles keep it, so it follows the mouse events the component gets.
    // A linked dial lights the guide without duplicating its readout.
    bool controlHighlighted = false;
    std::function<void (bool)> onGuideHover;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; updateGuide(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; updateGuide(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

    // How close to the line a press takes it, the handles' inset from the right edge, their radius and how close to a
    // handle a press takes it, in px.
    static constexpr float grabDistance = 5.0f, handleInset = 64.0f, handleRadius = 7.0f, hitRadius = 11.0f;
    // The pill's height and its inset from the left edge (or from the area it keeps clear of), in px.
    static constexpr float pillHeight = 20.0f, pillLeft = 14.0f;

    // How the value reads on the pill: "−40.0 dB", with a true minus.
    static juce::String pillText (double db);

private:
    void updateGuide()
    {
        if (onGuideHover) onGuideHover (hovered || isMouseDragging());
        repaint();
    }
    bool hovered = false;
    double valueDraggedBy (double from, float pixels, bool fine) override;

    const double scale;
    juce::Rectangle<float> clearOf;
    // Unless the owner attaches the line (Attach::byOwner).
    std::optional<juce::SliderParameterAttachment> attachment;
};

// The Depth Line: how far a dynamics stage lowers the signal under its Threshold (a Gate Range), shown hanging below
// the Threshold Line on the same scale and dragged up and down to set its own host parameter in dB, down being deeper.
// Laid over the graph with the graph's bounds, it draws a dashed dyn-range floor at Threshold less the depth, kept
// inside the graph (and above keepFloorAbove from its bottom), a bracket and a faint drop from the Threshold Line down
// to it, and on it, under the Threshold Line's handle, the suite's range handle (▲▼ in dyn-range, as eq1's Dynamic
// Range Handle: staple::handles::paintRangeHandle). Hovered or tabbed to, its caption shows at its left ("DEPTH 40.0
// dB"); dragged, the readout card. At rest neither shows, as every value on a graph in the suite. Only the handle's
// area (rangeHandleArea) and its caption while it shows take the mouse. A drag is one undo step, the second press of a double-click returns the default, the arrow
// keys step it while it has focus, and a screen reader finds it as a slider, as the Threshold Line. While Threshold is
// under the scale it is not drawn and takes no mouse.
class DepthLine : public KeyboardSlider
{
public:
    // Attached to depth, in dB, and following threshold, in dB, on a graph whose scale reaches scaleDb down; caption is
    // drawn upper-cased before the value. Both parameters must outlive the line.
    DepthLine (juce::RangedAudioParameter& depth, juce::RangedAudioParameter& threshold, const juce::String& caption = "Depth",
               double scaleDb = LevelGraph::scaleDb);
    ~DepthLine() override;

    // The handle's centre, or nothing while Threshold is under the scale.
    std::optional<juce::Point<float>> handleCentre() const;
    // The y where the floor is drawn, kept inside the graph and above keepFloorAbove from its bottom.
    float floorY() const;
    // The handle's caption, in this component's coordinates, where it shows.
    juce::Rectangle<float> captionBounds() const;
    // Whether the caption shows: while hovered or tabbed to, and not dragged (the readout card shows then).
    bool captionShown() const;
    // How far above the graph's bottom the floor stops at the lowest (gate1 keeps it clear of its control slab); 0 by
    // default.
    void keepFloorAbove (float fromBottom);

    double thresholdDb() const { return threshold; }

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    // Hover is kept here, as the Time-effect View's handles keep it, so it follows the mouse events the component gets.
    // A linked dial lights the guide without duplicating its readout.
    bool controlHighlighted = false;
    std::function<void (bool)> onGuideHover;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; updateGuide(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; updateGuide(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

private:
    void updateGuide()
    {
        if (onGuideHover) onGuideHover (hovered || isMouseDragging());
        repaint();
    }
    bool hovered = false;
    double valueDraggedBy (double from, float pixels, bool fine) override;
    float yOf (double db) const;

    const double scale;
    const juce::String caption;
    float lowestFromBottom = 0.0f;
    double threshold = 0.0;
    juce::SliderParameterAttachment attachment;
    juce::ParameterAttachment thresholdAttachment;
};

// The Close Line: where a gate with hysteresis closes, a host parameter in dB under the Threshold (gate1's Hysteresis),
// shown on the same scale as the Threshold Line and dragged up and down to set that offset, down being more. Laid over
// the graph with the graph's bounds, it draws a dashed line across it in the Threshold Line's colour at a lower
// strength, at Threshold less the offset, with its own control handle closeInset from the right edge (left of the
// Threshold Line's handle, so the two stay apart however small the offset). The Threshold Line's handle moves both,
// since the Close Line follows Threshold. Hovered or tabbed to, its caption shows left of its handle ("CLOSE 6.00 dB");
// dragged, the readout card; at rest neither, as every value on a graph in the suite. Only the line (within
// ThresholdLine::grabDistance), its handle and its caption while it shows take the mouse. A drag is one undo step,
// stopping at the parameter's ends, the second press of a double-click returns the default, the arrow keys step it while
// it has focus, and a screen reader finds it as a slider titled and read as its parameter is. Added after the Threshold
// Line, it follows it in Tab's order. While Threshold is under the scale it is not drawn and takes no mouse; a line
// below the graph's bottom is drawn at the bottom.
class CloseLine : public KeyboardSlider
{
public:
    // Attached to offset, in dB below Threshold, and following threshold, in dB, on a graph whose scale reaches scaleDb
    // down; caption is drawn upper-cased before the value. Both parameters must outlive the line.
    CloseLine (juce::RangedAudioParameter& offset, juce::RangedAudioParameter& threshold, const juce::String& caption = "Close",
               double scaleDb = LevelGraph::scaleDb);
    ~CloseLine() override;

    // The y the line is drawn at: Threshold less the offset, kept inside the component.
    float lineY() const;
    // The handle's centre, or nothing while Threshold is under the scale.
    std::optional<juce::Point<float>> handleCentre() const;
    // The handle's caption, in this component's coordinates, where it shows.
    juce::Rectangle<float> captionBounds() const;
    // Whether the caption shows: while hovered or tabbed to, and not dragged (the readout card shows then).
    bool captionShown() const;

    double thresholdDb() const { return threshold; }

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    // Hover is kept here, as the Threshold Line keeps it.
    // A linked dial lights the guide without duplicating its readout.
    bool controlHighlighted = false;
    std::function<void (bool)> onGuideHover;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; updateGuide(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; updateGuide(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

    // The handle's inset from the right edge, in px: ThresholdLine::handleInset plus room for both handles.
    static constexpr float closeInset = ThresholdLine::handleInset + 28.0f;

private:
    void updateGuide()
    {
        if (onGuideHover) onGuideHover (hovered || isMouseDragging());
        repaint();
    }
    bool hovered = false;
    double valueDraggedBy (double from, float pixels, bool fine) override;
    float yOf (double db) const;

    const double scale;
    const juce::String caption;
    double threshold = 0.0;
    juce::SliderParameterAttachment attachment;
    juce::ParameterAttachment thresholdAttachment;
};

} // namespace plugkit::ui
