// Copied from eq1's plugin/KeyboardSlider.cpp (eq1 at dbb1127), in namespace plugkit::ui; listed in eq1#231.

#include "plugkit/ui/WheelInput.h"
#include "KeyboardSlider.h"

#include <cmath>

#include "Accessibility.h"
#include "staple/LookAndFeel.h"
#include "staple/controls/ParseValue.h"

namespace plugkit::ui
{

KeyboardSlider::KeyboardSlider (const juce::String& name) : juce::Slider (name)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    // One stop for Tab: its text box, which a double-click edits, isn't another.
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
}

KeyboardSlider::~KeyboardSlider()
{
    mouseDrag.reset();
    endHeldStep();
}

void KeyboardSlider::cancelUserEdit()
{
    endMouseDrag();
    endHeldStep();
    wheelTravel = 0;
}

void KeyboardSlider::setValueFromUser (double value)
{
    if (! isEnabled()) return;
    const double before = getValue();
    setValue (value, juce::sendNotificationSync);
    if (activateOnChange && ! juce::approximatelyEqual (before, getValue()))
        activateOnChange();
}

bool KeyboardSlider::commitTypedText (const juce::String& text)
{
    if (! isEnabled() || text.trim().isEmpty())
        return false;
    const auto parsed = parseTypedValue ? parseTypedValue (text) : staple::parseValue (text, getTextValueSuffix().trim());
    if (parseTypedValue && ! parsed)
        return false;
    const double value = juce::jlimit (getMinimum(), getMaximum(), parsed.has_value() ? *parsed : getValueFromText (text));
    const ScopedDragNotification gesture (*this);
    setValueFromUser (value);
    return true;
}

juce::String KeyboardSlider::textToType (const juce::String& shown) const
{
    const auto suffix = getTextValueSuffix();
    return suffix.isNotEmpty() && shown.endsWith (suffix) ? shown.dropLastCharacters (suffix.length()) : shown;
}

bool KeyboardSlider::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if ((mods.getRawFlags() & ~juce::ModifierKeys::shiftModifier & juce::ModifierKeys::allKeyboardModifiers) != 0)
        return false;
    const int code = key.getKeyCode();
    // Match the second press of a double-click, including host-defined
    // defaults on non-linear controls. Leave modified Home to the host.
    if (code == juce::KeyPress::homeKey && ! mods.isAnyModifierKeyDown() && isEnabled()
        && isDoubleClickReturnEnabled() && ! isMouseDragging())
    {
        staple::LookAndFeel::keyUsed (*this);
        endHeldStep();
        if (! juce::approximatelyEqual (getValue(), getDoubleClickReturnValue()))
        {
            const ScopedDragNotification gesture (*this);
            setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
        }
        return true;
    }
    const int direction = code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey     ? 1
                          : code == juce::KeyPress::leftKey || code == juce::KeyPress::downKey ? -1
                                                                                                : 0;
    if (direction == 0 || ! isEnabled())
        return false;
    staple::LookAndFeel::keyUsed (*this);

    // The held drag starts first, so the step starts from whatever its drag start leaves.
    if (! held)
        held.emplace (*this);
    step (direction, mods.isShiftDown());
    return true;
}

bool wheelTargetsValue (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isAnyMouseButtonDown() || e.mods.isCtrlDown() || e.mods.isCommandDown()
        || wheel.isInertial || ! std::isfinite (wheel.deltaY) || ! std::isfinite (wheel.deltaX)
        || std::abs (wheel.deltaY) <= std::abs (wheel.deltaX))
        return false;

    // Follow the pointer source through fitted editors and hidden proxy sliders.
    if (! e.mods.isShiftDown() && ! e.mods.isAltDown())
        for (auto* c = e.eventComponent; c != nullptr; c = c->getParentComponent())
            if (auto* view = dynamic_cast<juce::Viewport*> (c); view && view->getViewedComponent()
                && (view->canScrollVertically() || view->canScrollHorizontally()))
                return false;
    return true;
}

bool KeyboardSlider::applyWheelStep (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled() || ! isScrollWheelEnabled() || mouseDrag || held || ! wheelTargetsValue (e, wheel))
        return false;
    const bool fine = e.mods.isShiftDown();
    const float delta = wheel.isReversed ? -wheel.deltaY : wheel.deltaY;
    const auto time = e.eventTime.toMilliseconds();
    // Accumulate small trackpad deltas. Discard fractional travel across
    // gestures, direction changes and Shift transitions.
    if (! wheel.isSmooth || time - lastWheelTime > 250 || fine != wheelFine || wheelTravel * delta < 0.0f)
        wheelTravel = 0.0f;
    lastWheelTime = time;
    wheelFine = fine;
    if (wheel.isSmooth)
    {
        constexpr float notch = 0.1f;
        wheelTravel += delta;
        if (std::abs (wheelTravel) < notch)
            return true;
        wheelTravel = std::fmod (wheelTravel, notch);
    }

    // A wheel tick is a complete host gesture. It has no matching key-up.
    const ScopedDragNotification gesture (*this);
    step (delta > 0.0f ? 1 : -1, fine);
    return true;
}

void KeyboardSlider::step (int direction, bool fine)
{
    const double from = getValue();
    double to;
    if (arrowSteps)
        to = juce::jlimit (getMinimum(), getMaximum(), from + direction * (fine ? arrowSteps->second : arrowSteps->first));
    else
        to = proportionOfLengthToValue (juce::jlimit (0.0, 1.0, valueToProportionOfLength (from) + direction * (fine ? 0.002 : 0.01)));
    // A step smaller than the interval would round back to where it started.
    if (const double interval = getInterval(); interval > 0.0 && std::abs (to - from) < interval)
        to = juce::jlimit (getMinimum(), getMaximum(), from + direction * interval);
    if (landStep != nullptr)
        to = landStep (from, to);
    setValueFromUser (to);
}

bool KeyboardSlider::keyStateChanged (bool isKeyDown)
{
    if (! isKeyDown)
        endHeldStep();
    return false;
}

void KeyboardSlider::focusGained (FocusChangeType cause)
{
    tabbedTo = cause == focusChangedByTabKey;
    juce::Slider::focusGained (cause);
}

void KeyboardSlider::focusLost (FocusChangeType cause)
{
    tabbedTo = false;
    endHeldStep();
    juce::Slider::focusLost (cause);
}

void KeyboardSlider::endHeldStep()
{
    held.reset();
}

void KeyboardSlider::startMouseDrag (const juce::MouseEvent& e, DragAxis axis, std::optional<double> pressed)
{
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || e.mods.isMiddleButtonDown())
        return;
    mouseDrag.reset();
    mouseDrag = std::make_unique<MouseDrag>();
    mouseDrag->axis = axis;
    const bool reset = e.getNumberOfClicks() >= 2 && isDoubleClickReturnEnabled();
    // A stationary press on a first-edit control must not capture a host
    // automation change as an undoable edit. Track presses and resets act now.
    if (! activateOnChange || pressed || reset) mouseDrag->gesture.emplace (*this);
    if (reset)
        setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
    else if (pressed.has_value())
        setValueFromUser (*pressed);
    if (! mouseDrag) return; // A synchronous parameter callback can cancel the edit.
    mouseDrag->lastPosition = mouseDrag->anchor = along (e);
    mouseDrag->lastValue = mouseDrag->anchorValue = getValue();
    mouseDrag->fine = e.mods.isShiftDown();
}

void KeyboardSlider::continueMouseDrag (const juce::MouseEvent& e)
{
    if (mouseDrag == nullptr)
        return;
    // A host update can arrive under a stationary pointer. Rebase the next
    // movement without replaying the old value or activating a dormant stage.
    const auto position = along (e);
    const bool shiftChanged = e.mods.isShiftDown() != mouseDrag->fine;
    if (shiftChanged || ! juce::approximatelyEqual (getValue(), mouseDrag->lastValue))
    {
        mouseDrag->fine = e.mods.isShiftDown();
        mouseDrag->anchor = shiftChanged ? position : mouseDrag->lastPosition;
        mouseDrag->lastValue = mouseDrag->anchorValue = getValue();
    }
    const bool moved = ! juce::approximatelyEqual (position, mouseDrag->lastPosition);
    mouseDrag->lastPosition = position;
    if (! moved || shiftChanged) return;
    if (! mouseDrag->gesture) mouseDrag->gesture.emplace (*this);
    setValueFromUser (valueDraggedBy (mouseDrag->anchorValue, position - mouseDrag->anchor, mouseDrag->fine));
    if (mouseDrag) mouseDrag->lastValue = getValue();
}

void KeyboardSlider::endMouseDrag()
{
    mouseDrag.reset();
}

float KeyboardSlider::along (const juce::MouseEvent& e) const
{
    if (mouseDrag->axis == DragAxis::horizontalVertical)
        return e.position.x - e.position.y;
    return mouseDrag->axis == DragAxis::vertical ? -e.position.y : e.position.x;
}

double KeyboardSlider::valueDraggedBy (double from, float, bool)
{
    return from;
}

void KeyboardSlider::setArrowSteps (double step, double fineStep)
{
    arrowSteps.emplace (step, fineStep);
}

void KeyboardSlider::describe (const juce::RangedAudioParameter& parameter)
{
    setTitle (parameter.getName (100));
    spokenValue = [&parameter] (double value) { return accessibility::spokenValue (parameter, parameter.convertTo0to1 (static_cast<float> (value))); };
}

void KeyboardSlider::childrenChanged()
{
    // The text box shows the value the slider itself is read with.
    for (auto* child : getChildren())
        child->setAccessible (false);
}

namespace
{
class SliderHandler final : public juce::AccessibilityHandler
{
public:
    explicit SliderHandler (KeyboardSlider& s)
        : juce::AccessibilityHandler (s, juce::AccessibilityRole::slider, {}, Interfaces { std::make_unique<Value> (s) })
    {
    }

private:
    class Value final : public juce::AccessibilityValueInterface
    {
    public:
        explicit Value (KeyboardSlider& s) : slider (s) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return slider.getValue(); }
        void setValue (double value) override
        {
            juce::Slider::ScopedDragNotification drag (slider);
            slider.setValueFromUser (value);
        }
        juce::String getCurrentValueAsString() const override
        {
            return slider.spokenValue != nullptr ? slider.spokenValue (slider.getValue()) : slider.getTextFromValue (slider.getValue());
        }
        // Read as typed: what the slider is read with ("−6.50 dB", "1.00 kHz") sets it back.
        void setValueAsString (const juce::String& text) override
        {
            slider.commitTypedText (text);
        }
        AccessibleValueRange getRange() const override
        {
            const double interval = slider.getInterval();
            return { { slider.getMinimum(), slider.getMaximum() }, interval > 0.0 ? interval : (slider.getMaximum() - slider.getMinimum()) * 0.01 };
        }

    private:
        KeyboardSlider& slider;
    };
};
} // namespace

std::unique_ptr<juce::AccessibilityHandler> KeyboardSlider::createAccessibilityHandler()
{
    return std::make_unique<SliderHandler> (*this);
}

} // namespace plugkit::ui
