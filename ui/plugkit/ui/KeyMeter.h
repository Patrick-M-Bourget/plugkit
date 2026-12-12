#pragma once

// New in plugkit, lifted from delay1's plugin/Visualizer.h and plugin/Visualizer.cpp (delay1 at 81e7f1b): its Key
// Meter, reading whether the Gate is on and whether the key is the Sidechain through two calls its plugin gives, where
// delay1's read its own processor's settings, and repainting itself when either changes.

#include "plugkit/OutputLevel.h"
#include "plugkit/ui/LevelBallistics.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>

namespace plugkit::ui
{

// The Key Meter: the level of the key that a wet signal's Gate and Ducker listen to (the input, or the Sidechain on Key
// Source Sidechain), 0 to −60 dBFS, its scale (0, −20, −40, −60) at its left, rising at once and falling at 20 dB/s
// (LevelBallistics). The bar is drawn in the quiet text colour, or teal (colour::anSc) while the key is the Sidechain.
//
// While the Gate is on, Gate Threshold is a red line (colour::dynRange) across the bar with a pointer at its right,
// dragged up and down to set it: a press and its drag are one gesture, one undo step, moving it by the bar's 60 dB per
// its height in pixels (a quarter of that with Shift) and stopping at the parameter's ends; a double-click sets it back
// to its default. Only the line, within grabDistance, takes the mouse, and while the Gate is off nothing does.
//
// Its plugin feeds it the key's level once an editor tick (update), from the same read of its level feed that feeds its
// Time-effect View, as that read resets the peaks. A screen reader reads it as "Key Level"; it skips the line, the
// plugin's Gate knob being the same control.
class KeyMeter final : public juce::Component
{
public:
    // Attached to threshold, Gate Threshold in dBFS; gateOn says whether the Gate is on, and keyIsSidechain whether the
    // key is the Sidechain (none: never). threshold must outlive the meter.
    KeyMeter (juce::RangedAudioParameter& threshold, std::function<bool()> gateOn, std::function<bool()> keyIsSidechain = {});
    ~KeyMeter() override;

    // The key's level read seconds after the one before, in dBFS. Repaints only when what it draws changes.
    void update (double keyDb, double seconds);
    double shownDb() const { return shown; }
    // Whether its bar still shows a level, falling: an editor tick keeps running while it does.
    bool isMoving() const { return shown > -60.0; }

    // Where a level sits on the scale, 0 at -60 dBFS and below to 1 at 0 dBFS, linear in dB.
    static double position (double db);
    // The bar's area, and where Gate Threshold's line is (or nothing while the Gate is off).
    juce::Rectangle<float> barArea() const;
    std::optional<float> thresholdY() const;
    bool isDragging() const { return dragging; }

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    // The scale's width at the left, the bar's widest, and how near the line a press takes it, in px.
    static constexpr int scaleWidth = 26;
    static constexpr float barWidth = 14.0f, grabDistance = 6.0f;

private:
    bool keyOnSidechain() const { return keyIsSidechain && keyIsSidechain(); }

    juce::RangedAudioParameter& parameter;
    juce::ParameterAttachment attachment;
    const std::function<bool()> gateOn, keyIsSidechain;
    LevelBallistics ballistics;
    double shown = levelFloorDb;
    float dragStartDb = 0.0f;
    bool dragging = false;
    // What the last paint drew besides the level: the line and the bar's colour.
    bool drawnGate = false, drawnSidechain = false;
};

} // namespace plugkit::ui
