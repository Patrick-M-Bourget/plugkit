#pragma once

// Copied from eq1's plugin/KeyboardSlider.h (eq1 at dbb1127), in namespace plugkit::ui; listed in eq1#231.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace plugkit::ui
{

// A Slider that keyboard focus reaches by Tab, once (not again in its text box), though a click
// leaves focus where it was. The arrow keys step it 1% of its normalised range, 0.2% with Shift (so
// Frequency and Q step evenly in log), within its range and at least one interval, unless it is given
// steps in its own units (setArrowSteps: Gain Scale's 5%, 1% with Shift). A key held, with
// its repeats, is one drag: one gesture on a host parameter, so one undo step, ended by the key's
// release or by losing focus.
//
// A screen reader reads it as one element: its title and its value with the unit (its text box isn't
// another).
class KeyboardSlider : public juce::Slider
{
public:
    explicit KeyboardSlider (const juce::String& name = {});
    ~KeyboardSlider() override;

    // Where a step from from towards to lands, for a slider whose positions aren't all values;
    // by default, to.
    std::function<double (double from, double to)> landStep;

    // The arrow keys step it by step, or fineStep with Shift, in its own units, rather than by a
    // proportion of its range.
    void setArrowSteps (double step, double fineStep);

    // What a screen reader reads as its value; by default, its text.
    std::function<juce::String (double value)> spokenValue;
    // Titled with the parameter's name, and read with its value and unit (accessibility::spokenValue).
    void describe (const juce::RangedAudioParameter& parameter);

    // Directional values (e.g. "40 L") have a stricter grammar. A rejected
    // value leaves the parameter and its undo history alone.
    std::function<std::optional<double> (const juce::String&)> parseTypedValue;

    // Short correction for rejected entries, evaluated in the current mode.
    std::function<juce::String()> typedValueHint;

    // Text typed for a value: read by staple::parseValue in the value suffix's unit, else by the
    // slider's own text (a parameter's, once attached), clamped to the range and set as one gesture.
    // False if it is disabled or the text is blank.
    bool commitTypedText (const juce::String& text);
    // What a type-in field starts with for a value shown as shown: shown without the value suffix.
    juce::String textToType (const juce::String& shown) const;

    // Opt-in stage power. Fired inside the user gesture after a real, snapped value
    // change. Host updates, programmatic writes and resets never call this.
    std::function<void()> activateOnChange;
    virtual void cancelUserEdit();
    void setValueFromUser (double value);

    // Forwarded from a knob, its outer lane or a draggable footer value.
    // False leaves the event to the enclosing viewport.
    bool applyWheelStep (const juce::MouseEvent&, const juce::MouseWheelDetails&);

    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusGained (FocusChangeType cause) override;
    void focusLost (FocusChangeType cause) override;

    // Whether it has the keyboard focus because the user tabbed to it: a window that opens focuses its first control,
    // and a press focuses what it lands on, neither of which should light a graph's value (the Threshold and Depth
    // Lines' pill and caption show on hover, drag or this).
    bool focusedByKeyboard() const { return tabbedTo && hasKeyboardFocus (false); }

protected:
    // A mouse drag along one axis, from where the press left it: the press, its drag and its release are
    // one gesture (one undo step), and the value moves by valueDraggedBy from where the drag is anchored.
    // Shift pressed or let go mid-drag re-anchors where the value is. The second press of a double-click
    // sets the double-click return value (juce::Slider's setDoubleClickReturnValue) inside that gesture
    // and anchors there, so a drag carries on from it; the double-click JUCE sends after the release
    // has nothing more to do.
    enum class DragAxis
    {
        vertical,  // pixels up
        horizontal, // pixels right
        horizontalVertical // rotary controls accepting both right and up
    };
    // A press that sets a value itself (a click on a track) passes it as pressed: the drag anchors there.
    void startMouseDrag (const juce::MouseEvent& e, DragAxis axis = DragAxis::vertical, std::optional<double> pressed = {});
    void continueMouseDrag (const juce::MouseEvent& e);
    void endMouseDrag();
    bool isMouseDragging() const { return mouseDrag != nullptr; }
    // Where a drag of pixels from the anchor's value, from, lands (fine with Shift); by default, from.
    virtual double valueDraggedBy (double from, float pixels, bool fine);

private:
    bool tabbedTo = false;
    struct MouseDrag
    {
        explicit MouseDrag (KeyboardSlider& slider) : gesture (slider) {}
        DragAxis axis = DragAxis::vertical;
        float anchor = 0.0f;
        double anchorValue = 0.0;
        bool fine = false;
        ScopedDragNotification gesture;
    };
    std::unique_ptr<MouseDrag> mouseDrag;
    float along (const juce::MouseEvent& e) const;

    void step (int direction, bool fine);
    float wheelTravel = 0.0f;
    juce::int64 lastWheelTime = 0;
    bool wheelFine = false;
    void endHeldStep();
    void childrenChanged() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    std::optional<ScopedDragNotification> held; // while an arrow key is held
    std::optional<std::pair<double, double>> arrowSteps;
};

} // namespace plugkit::ui
