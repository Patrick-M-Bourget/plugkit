#pragma once

// Copied from eq1's plugin/DynamicRangeRing.h (eq1 at 9f171ae), in namespace staple, without what ties it to eq1's Bands
// (which Band it shows, its parameters, and where its Live Gain comes from); listed in eq1#231.

#include "../../EditorTick.h"
#include "../../KeyboardSlider.h"
#include "Knob.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>

namespace staple
{

// A range set from a knob's value, as a ring in the knob's outer lane (eq1's Dynamic Range ring around its Gain knob,
// HANDOFF.md §4 "Dynamic Range ring"): a flat lane, the range from the knob's value to value + range (clipped to the
// knob's sweep) in a red radial gradient, faint while bypassed says so, what the live value does over it in yellow, and a
// ▲▼ hint at the range's end. Dragging the lane sets the range, tokens::knob::ringDbPerDrag per 200 px (800 px with
// Shift) rounded to 0.5, and a double-click on it sets 0, each one undo step. Alt with the arrows on the knob step it 1
// (0.5 with Shift), as the arrows do on the ring itself.
//
// The ring is its own element for the keyboard and screen readers, a slider its owner attaches and describes, over the
// knob: it paints nothing itself, and lets the mouse through to the knob. It asks liveValue on the editor's tick
// (EditorTick), which it keeps at 60 Hz while the arc moves.
class RangeRing : public plugkit::ui::KeyboardSlider, public Knob::RingHandler, private juce::KeyListener, private plugkit::ui::EditorTick::Client
{
public:
    RangeRing (Knob& knob, const juce::String& name);
    ~RangeRing() override;

    // Where the range sits against the knob's value: from it (eq1's Dynamic Range, the default), hanging below it (gate1's
    // Hysteresis, how far under Threshold the gate closes), or centred on it (a Knee's span around Threshold). Below and
    // centred take a range of 0 or more; dragging up widens every placement.
    enum class Placement
    {
        fromValue,
        belowValue,
        centredOnValue
    };
    void setPlacement (Placement placement);
    // The lane: width wide, centred offset outside the knob's face; eq1's 12 px at 10 px unless set. On a main row's knob
    // use ParameterRing's narrower lane, so the ring fits mainPanel::heroColumn.
    void setLane (float width, float offset);
    Placement getPlacement() const { return placement; }
    // The range's ends in the knob's units for the knob's value and range, as placed (not yet clipped to the sweep), low
    // end first.
    juce::Range<double> rangeEnds (double value, double range) const;
    // Where the ▲▼ hint sits, in the knob's units: the end the range grows towards.
    double hintAt (double value, double range) const;

    // What the live value is now, in the knob's units, while the ring shows a range other than 0 and is visible; none
    // while it isn't moving away from the knob's value (or isn't heard).
    std::function<std::optional<double>()> liveValue;
    // Whether the range is bypassed: drawn faint.
    std::function<bool()> bypassed;

    // Whether it sets a range now (its owner has attached it), or draws only its lane.
    void setActive (bool on);
    bool setsRange() const { return active; }
    // Absent from the knob and from Tab while unavailable.
    void setAvailable (bool available);

    // The live arc as last painted: from the knob's value to this, or none.
    std::optional<double> liveGainShown() const { return live; }
    // The range arc's opacity: faint while bypassed.
    float rangeAlpha() const;

    void paint (juce::Graphics&) override {}
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override { return KeyboardSlider::keyStateChanged (isKeyDown); }
    void valueChanged() override;
    void focusGained (FocusChangeType cause) override;
    void focusLost (FocusChangeType cause) override;

    void enablementChanged() override;

    // Knob::RingHandler
    bool isInteractive() const override { return active && isEnabled() && isVisible(); }
    void paintRing (juce::Graphics& g, Knob& knob, juce::Point<float> centre, float inner, float outer) override;
    void ringMouseDown (Knob&, const juce::MouseEvent& e) override;
    void ringMouseDrag (Knob&, const juce::MouseEvent& e) override;
    void ringMouseUp (Knob&, const juce::MouseEvent& e) override;
    juce::String ringTitle() override;
    juce::String ringValue() override;
    // Typed into through the knob's Readout while it shows the ring's content: the value without " dB", set as one
    // gesture on Enter.
    bool ringAcceptsTypedText() const override { return true; }
    bool ringTakesAltDrag() const override { return active && isVisible(); }
    juce::String ringTextToType() override;
    void ringCommitTypedText (const juce::String& text) override;

protected:
    // Forgets the live arc and ends a drag: for its owner as it attaches another range.
    void restart();

    Knob& knob;

private:
    // Alt with an arrow on the knob.
    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    bool keyStateChanged (bool isKeyDown, juce::Component* origin) override;
    void tick (double seconds) override;
    bool isActive() const override { return moving; }
    double valueDraggedBy (double from, float pixels, bool fine) override;

    bool active = false;
    Placement placement = Placement::fromValue;
    float laneWidth = tokens::knob::ringLane, laneOffset = tokens::knob::ringOffset;
    std::optional<double> live;
    bool moving = false; // the last tick moved the live arc
};

} // namespace staple
