// Copied from eq1's plugin/DynamicRangeRing.cpp (eq1 at 9f171ae), in namespace staple, without what ties it to eq1's
// Bands; listed in eq1#231.

#include "plugkit/ui/GlobalBypassFade.h"
#include "RangeRing.h"

#include "../LookAndFeel.h"
#include "../Tokens.h"

#include <cmath>

namespace staple
{

namespace
{
namespace colour = tokens::colour;

// Where the knob shows a value, as an angle clockwise from 12 o'clock: clipped to its sweep.
float angleOn (Knob& knob, double value)
{
    const double proportion = knob.valueToProportionOfLength (juce::jlimit (knob.getMinimum(), knob.getMaximum(), value));
    return juce::degreesToRadians (tokens::knob::sweepDegrees * (static_cast<float> (proportion) - 0.5f));
}

juce::ColourGradient radial (juce::Point<float> centre, float inner, float outer, juce::Colour innerColour, juce::Colour outerColour)
{
    juce::ColourGradient gradient (innerColour, centre, outerColour, centre.translated (outer, 0.0f), true);
    gradient.addColour (inner / outer, innerColour);
    return gradient;
}

// The live arc repaints only past this much change.
constexpr double repaintStep = 0.01;
} // namespace

RangeRing::RangeRing (Knob& k, const juce::String& name)
    : KeyboardSlider (name), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), knob (k)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setInterceptsMouseClicks (false, false);
    setArrowSteps (1.0, 0.5);
    setDoubleClickReturnValue (true, 0.0);
    knob.setRing (this, laneWidth, laneOffset, tokens::knob::ringHitWidth);
    knob.addKeyListener (this);
}

RangeRing::~RangeRing()
{
    cancelUserEdit();
    knob.removeKeyListener (this);
    knob.setRing (nullptr);
}

void RangeRing::restart()
{
    cancelUserEdit();
    live.reset();
    moving = false;
}

void RangeRing::setLane (float width, float offset)
{
    laneWidth = width;
    laneOffset = offset;
    if (isVisible())
        knob.setRing (this, laneWidth, laneOffset, tokens::knob::ringHitWidth);
}

void RangeRing::setPlacement (Placement p)
{
    placement = p;
    knob.ringChanged();
}

juce::Range<double> RangeRing::rangeEnds (double value, double range) const
{
    switch (placement)
    {
        case Placement::belowValue:
            return { value - std::abs (range), value };
        case Placement::centredOnValue:
            return { value - std::abs (range) / 2.0, value + std::abs (range) / 2.0 };
        case Placement::fromValue:
            break;
    }
    return { std::min (value, value + range), std::max (value, value + range) };
}

double RangeRing::hintAt (double value, double range) const
{
    switch (placement)
    {
        case Placement::belowValue:
            return value - std::abs (range);
        case Placement::centredOnValue:
            return value + std::abs (range) / 2.0;
        case Placement::fromValue:
            break;
    }
    return value + range;
}

void RangeRing::enablementChanged()
{
    // Host automation can switch off the ring while the face remains editable.
    if (! isEnabled())
        cancelUserEdit();
    KeyboardSlider::enablementChanged();
    knob.ringChanged();
}

void RangeRing::setActive (bool on)
{
    if (! on)
        cancelUserEdit();
    active = on;
    knob.ringChanged();
}

void RangeRing::setAvailable (bool available)
{
    if (available == isVisible())
        return;
    if (! available)
        cancelUserEdit();
    setVisible (available);
    knob.ringChanged();
    if (available)
        knob.setRing (this, laneWidth, laneOffset, tokens::knob::ringHitWidth);
    else
        knob.setRing (nullptr);
}

float RangeRing::rangeAlpha() const
{
    return active && bypassed != nullptr && bypassed() ? tokens::knob::ringRangeBypassedAlpha : tokens::knob::ringRangeAlpha;
}

//==============================================================================
void RangeRing::paintRing (juce::Graphics& g, Knob& k, juce::Point<float> centre, float inner, float outer)
{
    const float radius = (inner + outer) / 2.0f, width = outer - inner;
    namespace style = tokens::knob::refined;
    const bool refined = k.getLook() == Knob::Look::refined;
    const bool lit = refined && active && k.ringHighlighted();
    const auto stroke = juce::PathStrokeType (refined ? style::ringLane + (lit ? 1.0f : 0.0f) : width, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    const auto arc = [&] (float from, float to) {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, std::min (from, to), std::max (from, to), true);
        return path;
    };
    const float sweep = juce::degreesToRadians (tokens::knob::sweepDegrees / 2.0f);

    // The lane.
    const auto track = staple::LookAndFeel::accent (k, colour::structureLine);
    const bool over = active && k.ringHighlighted();
    g.setColour (refined ? track.withAlpha (over ? style::ringTrackHoverAlpha : style::ringTrackAlpha)
                         : over ? track.withAlpha (0.25f) : colour::knobRingLane);
    g.strokePath (arc (-sweep, sweep), refined ? juce::PathStrokeType (style::ringTrack) : stroke);
    if (! active)
        return;

    // The range, as placed against the knob's value, and the live value's movement over it. An empty range still shows
    // a stub at the value, so the knob reads as having a ring.
    const double value = k.getValue(), range = getValue();
    const float valueAngle = angleOn (k, value);
    const auto ends = rangeEnds (value, range);
    const float lowAngle = angleOn (k, ends.getStart()), highAngle = angleOn (k, ends.getEnd());
    const auto rangeInk = refined ? staple::LookAndFeel::accent (k, colour::dynRange) : colour::dynRange;
    auto gradient = radial (centre, inner, outer, refined ? rangeInk : colour::dynRangeInner, rangeInk);
    gradient.multiplyOpacity (rangeAlpha());
    g.setGradientFill (gradient);
    if (! juce::exactlyEqual (range, 0.0) && ! juce::approximatelyEqual (lowAngle, highAngle))
        g.strokePath (arc (lowAngle, highAngle), stroke);
    else
    {
        const float stub = juce::degreesToRadians (tokens::knob::ringStubDegrees) / 2.0f;
        g.strokePath (arc (valueAngle - stub, valueAngle + stub), stroke);
    }
    if (live.has_value())
    {
        const float at = angleOn (k, *live);
        // Keep the editable span visible at full reduction, even with a matching accent.
        if (refined && radius - k.getFaceRadius() >= style::ringOffset)
        {
            const float meterRadius = radius - 4.0f;
            juce::Path meter;
            meter.addCentredArc (centre.x, centre.y, meterRadius, meterRadius, 0.0f,
                                 std::min (at, valueAngle), std::max (at, valueAngle), true);
            g.setColour (colour::dynLive);
            g.strokePath (meter, juce::PathStrokeType (style::ringLane));
        }
        else
        {
            g.setGradientFill (radial (centre, inner, outer, colour::dynLiveInner, colour::dynLive));
            g.strokePath (arc (valueAngle, at), stroke);
        }
    }

    // The ▲▼ hint at the range's end, pointing along the ring.
    juce::Path hint;
    hint.addTriangle (-2.4f, -1.2f, 2.4f, -1.2f, 0.0f, -4.4f);
    hint.addTriangle (-2.4f, 1.2f, 2.4f, 1.2f, 0.0f, 4.4f);
    const float end = angleOn (k, hintAt (value, range));
    const auto tip = centre.translated (radius * std::sin (end), -radius * std::cos (end));
    if (refined)
    {
        g.setColour (rangeInk.withMultipliedAlpha (rangeAlpha()));
        const float dot = style::ringDot + (lit ? 2.0f : 0.0f);
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre (tip));
    }
    else
    {
        g.setColour (colour::ringHint);
        g.fillPath (hint, juce::AffineTransform::rotation (end + juce::MathConstants<float>::halfPi).translated (tip.x, tip.y));
    }

    // Its own focus ring, round the lane, while it has keyboard focus.
    if (hasKeyboardFocus (false))
        if (auto* staple = dynamic_cast<LookAndFeel*> (&getLookAndFeel()); staple != nullptr && staple->isFocusRingShown())
        {
            g.setColour (colour::focus);
            g.drawEllipse (juce::Rectangle<float> (2.0f * outer, 2.0f * outer).withCentre (centre).expanded (tokens::size::focusWidth / 2.0f),
                           tokens::size::focusWidth);
        }
}

void RangeRing::ringMouseDown (Knob&, const juce::MouseEvent& e)
{
    if (active)
        startMouseDrag (e);
}

void RangeRing::ringMouseDrag (Knob&, const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void RangeRing::ringMouseUp (Knob&, const juce::MouseEvent&)
{
    endMouseDrag();
}

double RangeRing::valueDraggedBy (double from, float pixels, bool fine)
{
    const float travel = fine ? tokens::knob::fineDragPixels : tokens::knob::dragPixels;
    const double value = from + pixels / travel * tokens::knob::ringDbPerDrag;
    return juce::jlimit (getMinimum(), getMaximum(), std::round (value * 2.0) / 2.0);
}

juce::String RangeRing::ringTitle() { return getTitle(); }

juce::String RangeRing::ringValue() { return spokenValue != nullptr ? spokenValue (getValue()) : getTextFromValue (getValue()); }

juce::String RangeRing::ringTextToType() { return ringValue().upToFirstOccurrenceOf (" dB", false, false); }

void RangeRing::ringCommitTypedText (const juce::String& text)
{
    // KeyboardSlider's parse, set as one gesture (its begin and end change), as every typed value is.
    if (isInteractive() && commitTypedText (text))
        knob.ringChanged();
}

//==============================================================================
bool RangeRing::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::F2Key)
        return isEnabled() && ringTakesAltDrag() && knob.editFromKeyboard (true);
    if (! KeyboardSlider::keyPressed (key)) return false;
    knob.showRingKeyFeedback();
    return true;
}

bool RangeRing::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! mods.isAltDown() || ! isVisible() || ! active)
        return false;
    return keyPressed (juce::KeyPress (key.getKeyCode(), mods.withoutFlags (juce::ModifierKeys::altModifier), key.getTextCharacter()));
}

bool RangeRing::keyStateChanged (bool isKeyDown, juce::Component*)
{
    if (! isKeyDown)
        KeyboardSlider::keyStateChanged (false);
    return false;
}

void RangeRing::focusGained (FocusChangeType cause)
{
    KeyboardSlider::focusGained (cause);
    knob.repaint();
}

void RangeRing::focusLost (FocusChangeType cause)
{
    KeyboardSlider::focusLost (cause);
    knob.endRingKeyFeedback();
    knob.repaint();
}

void RangeRing::valueChanged()
{
    knob.ringChanged();
}

void RangeRing::tick (double)
{
    // A held Alt+arrow on the knob ends when the knob loses focus.
    if (! knob.hasKeyboardFocus (false) && ! hasKeyboardFocus (false))
        KeyboardSlider::keyStateChanged (false);
    if (! active)
        return;

    std::optional<double> now;
    if (isVisible() && ! juce::exactlyEqual (getValue(), 0.0) && liveValue != nullptr && plugkit::ui::GlobalBypassFade::signalActivity (knob) > 0)
        now = liveValue();
    moving = now.has_value() != live.has_value() || (now.has_value() && std::abs (*now - *live) > repaintStep);
    if (moving)
    {
        live = now;
        knob.repaint();
    }
}

} // namespace staple
