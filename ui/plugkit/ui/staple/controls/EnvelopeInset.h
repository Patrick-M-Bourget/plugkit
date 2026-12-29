#pragma once

// New in plugkit: gate1's Timing inset (gate1's plugin/Body.h and Body.cpp, TimingInset, at gate1 main e443ce5), made
// general so any plugin can show an envelope's timing the same way (Pat, 2026-12-13: every UI piece lives in plugkit,
// no local copies). gate1 shows its Gate's Attack, Hold and Release; comp1's and limiter1's attack and release, or
// delay1's Duck & Gate, can show theirs.
//
// A small raised card in a display's corner (gate1's sits top-left, under its mode switch) drawing an envelope's timed
// parts as one shape, in equal parts side by side: a rise climbs to the top over its part, a hold stays at the top, a
// fall drops to the bottom. Each part has a handle at the end of its segment, placed along the part by its time (where
// the caller's mapping puts it: log for an attack or release, as a time knob turns), its name under the part, and its
// time under the name while its handle is hovered or dragged, as every value on a display in the suite.
//
// Dragging a handle left and right moves that part's time, across the part being the time's whole travel (Shift for a
// quarter of the speed), as one gesture and one undo step, stopping at either end; a double-click returns its
// parameter's default. Only the handles take the mouse: a press anywhere else passes through to the display under it
// (hitTest is false there). A screen reader skips it: the knobs that set the same parameters are the accessible ones.
// It reads the times in use on the editor's tick, so automation and the knobs move the handles.
//
//   using Part = staple::EnvelopeInset::Part;
//   staple::EnvelopeInset timing ({ Part { "Attack", attackParameter, Part::Kind::rise, attackToPosition, positionToAttack },
//                                   Part { "Release", releaseParameter, Part::Kind::fall, releaseToPosition, positionToRelease } });
//   display.addAndMakeVisible (timing);
//   timing.setBounds (display.getX() + 12, display.getY() + 40, timing.idealWidth(), staple::EnvelopeInset::height);
//
// A part's parameter can be a trim of a time set elsewhere: then the caller
// gives timeNow (the time in use, not the parameter's) and valueFor (the parameter's value that gives a dragged time).

#include "../../EditorTick.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace staple
{

class EnvelopeInset final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    struct Part
    {
        // Where the part's segment goes: up to the top, along the top, or down to the bottom.
        enum class Kind
        {
            rise,
            hold,
            fall
        };

        juce::String name;
        juce::RangedAudioParameter* parameter = nullptr;
        Kind kind = Kind::rise;
        // Where a time sits along the part, 0 to 1, and back: the caller's mapping (log for an attack or release).
        std::function<float (double time)> positionOf;
        std::function<double (float position)> timeAt;
        // The time in use now. By default the parameter's own value, in its units.
        std::function<double()> timeNow {};
        // The parameter's value, in its units, that gives a dragged time. By default the time itself.
        std::function<double (double time)> valueFor {};
        // A time as text, under the part's name while its handle is lit. By default milliseconds ("12 ms", "1.20 s").
        std::function<juce::String (double time)> text {};
    };

    // Optional normalised rise for the first segment. Handles keep their time mapping.
    std::function<float (float)> riseAt;

    explicit EnvelopeInset (std::vector<Part> parts);
    ~EnvelopeInset() override;

    size_t numParts() const { return parts.size(); }
    // The plot inside the card's padding, over the names; the shape spans it.
    juce::Rectangle<float> plotArea() const;
    // Part index's handle, where its segment ends.
    juce::Point<float> handleCentre (size_t index) const;
    // The handle the pointer is over, or being dragged.
    std::optional<size_t> hoveredPart() const { return hovered; }
    std::optional<size_t> draggedPart() const { return dragging; }
    // The time part index shows now.
    double shownTime (size_t index) const { return shownTimes[index]; }

    // The card's width for its parts (gate1's three parts are 312 px), and its height.
    int idealWidth() const { return 2 * static_cast<int> (padding) + static_cast<int> (parts.size()) * partWidth; }
    static constexpr int partWidth = 96, height = 118;
    static constexpr float padding = 12.0f, handleRadius = 6.0f, hitRadius = 10.0f;

    // The default text for a time in ms: "12 ms" ("4.5 ms" under 10), "1.20 s" from a second.
    static juce::String millisecondsText (double ms);

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void tick (double) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    std::optional<size_t> handleAt (juce::Point<float> p) const;
    double timeNow (size_t index) const;
    void readTimes();

    std::vector<Part> parts;
    std::vector<float> shown;       // each time's position along its part, as drawn
    std::vector<double> shownTimes; // each time as drawn
    std::optional<size_t> hovered, dragging;
    float dragFrom = 0.0f;
};

} // namespace staple
