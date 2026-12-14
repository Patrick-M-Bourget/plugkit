// New in plugkit: the multi-function knob's second control, on RangeRing's lane and hint (RangeRing.cpp).

#include "ParameterRing.h"

#include "../LookAndFeel.h"
#include "../Tokens.h"

#include <cmath>

namespace staple
{

namespace
{
namespace colour = tokens::colour;

// A proportion of the knob's sweep as an angle clockwise from 12 o'clock.
float angleOf (double proportion)
{
    return juce::degreesToRadians (tokens::knob::sweepDegrees * (static_cast<float> (proportion) - 0.5f));
}
} // namespace

ParameterRing::ParameterRing (Knob& k, juce::RangedAudioParameter& parameter, Fill f)
    : KeyboardSlider (parameter.getName (64)),
      plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      knob (k),
      attachment (parameter, *this),
      fill (f),
      arcColour (colour::text2)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setInterceptsMouseClicks (false, false);
    describe (parameter);
    setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    knob.setRing (this, lane, offset);
    knob.addKeyListener (this);
}

ParameterRing::~ParameterRing()
{
    endMouseDrag();
    knob.removeKeyListener (this);
    knob.setRing (nullptr);
}

void ParameterRing::setColour (juce::Colour c)
{
    arcColour = c;
    knob.repaint();
}

juce::Range<double> ParameterRing::filled()
{
    const double at = valueToProportionOfLength (getValue());
    const double origin = fill == Fill::fromCentre ? 0.5 : 0.0;
    return { std::min (origin, at), std::max (origin, at) };
}

//==============================================================================
void ParameterRing::paintRing (juce::Graphics& g, Knob&, juce::Point<float> centre, float inner, float outer)
{
    const float radius = (inner + outer) / 2.0f, width = outer - inner;
    const auto stroke = juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    const auto arc = [&] (float from, float to) {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        return path;
    };

    // The lane, then the value over it. The knob dims both while it or the ring is disabled.
    g.setColour (colour::knobRingLane);
    g.strokePath (arc (angleOf (0.0), angleOf (1.0)), stroke);
    const auto span = filled();
    if (! juce::approximatelyEqual (span.getStart(), span.getEnd()))
    {
        g.setColour (arcColour.withMultipliedAlpha (isEnabled() ? tokens::knob::ringRangeAlpha : tokens::motion::disabledAlpha));
        g.strokePath (arc (angleOf (span.getStart()), angleOf (span.getEnd())), stroke);
    }

    // The ▲▼ hint at the value, pointing along the ring.
    juce::Path hint;
    hint.addTriangle (-2.4f, -1.2f, 2.4f, -1.2f, 0.0f, -4.4f);
    hint.addTriangle (-2.4f, 1.2f, 2.4f, 1.2f, 0.0f, 4.4f);
    const float end = angleOf (valueToProportionOfLength (getValue()));
    g.setColour (colour::ringHint);
    g.fillPath (hint, juce::AffineTransform::rotation (end + juce::MathConstants<float>::halfPi)
                          .translated (centre.x + radius * std::sin (end), centre.y - radius * std::cos (end)));

    // Its own focus ring, round the lane, while it has keyboard focus.
    if (hasKeyboardFocus (false))
        if (auto* staple = dynamic_cast<LookAndFeel*> (&getLookAndFeel()); staple != nullptr && staple->isFocusRingShown())
        {
            g.setColour (colour::focus);
            g.drawEllipse (juce::Rectangle<float> (2.0f * outer, 2.0f * outer).withCentre (centre).expanded (tokens::size::focusWidth / 2.0f),
                           tokens::size::focusWidth);
        }
}

void ParameterRing::ringMouseDown (Knob&, const juce::MouseEvent& e)
{
    if (isEnabled())
        startMouseDrag (e);
}

void ParameterRing::ringMouseDrag (Knob&, const juce::MouseEvent& e)
{
    continueMouseDrag (e);
}

void ParameterRing::ringMouseUp (Knob&, const juce::MouseEvent&)
{
    endMouseDrag();
}

double ParameterRing::valueDraggedBy (double from, float pixels, bool fine)
{
    const float travel = fine ? tokens::knob::fineDragPixels : tokens::knob::dragPixels;
    const double proportion = juce::jlimit (0.0, 1.0, valueToProportionOfLength (from) + pixels / travel);
    return proportionOfLengthToValue (proportion);
}

juce::String ParameterRing::ringTitle() { return getTitle(); }

juce::String ParameterRing::ringValue() { return spokenValue != nullptr ? spokenValue (getValue()) : getTextFromValue (getValue()); }

juce::String ParameterRing::ringTextToType() { return textToType (getTextFromValue (getValue())); }

void ParameterRing::ringCommitTypedText (const juce::String& text)
{
    // KeyboardSlider's parse, set as one gesture (its begin and end change), as every typed value is.
    if (commitTypedText (text))
        knob.ringChanged();
}

//==============================================================================
bool ParameterRing::keyPressed (const juce::KeyPress& key)
{
    return KeyboardSlider::keyPressed (key);
}

bool ParameterRing::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! mods.isAltDown() || ! isVisible() || ! isEnabled())
        return false;
    return KeyboardSlider::keyPressed (juce::KeyPress (key.getKeyCode(), mods.withoutFlags (juce::ModifierKeys::altModifier), key.getTextCharacter()));
}

bool ParameterRing::keyStateChanged (bool isKeyDown, juce::Component*)
{
    if (! isKeyDown)
        KeyboardSlider::keyStateChanged (false);
    return false;
}

void ParameterRing::tick (double)
{
    // A held Alt+arrow on the knob ends when the knob loses focus.
    if (! knob.hasKeyboardFocus (false) && ! hasKeyboardFocus (false))
        KeyboardSlider::keyStateChanged (false);
}

void ParameterRing::focusGained (FocusChangeType cause)
{
    KeyboardSlider::focusGained (cause);
    knob.repaint();
}

void ParameterRing::focusLost (FocusChangeType cause)
{
    KeyboardSlider::focusLost (cause);
    knob.repaint();
}

void ParameterRing::valueChanged()
{
    knob.ringChanged();
}

void ParameterRing::enablementChanged()
{
    if (! isEnabled())
        endMouseDrag();
    knob.repaint();
}

} // namespace staple
