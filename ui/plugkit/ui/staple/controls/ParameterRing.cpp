// New in plugkit: the multi-function knob's second control, on RangeRing's lane and hint (RangeRing.cpp).

#include "ParameterRing.h"
#include "ParseValue.h"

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
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&parameter))
    {
        choices = choice->choices.size();
        // The arrows step one choice.
        setArrowSteps (1.0, 1.0);
    }
    else
    {
        // Use the parameter label even when the readout omits the unit. A
        // float parameter's fallback parser can turn invalid text into zero.
        const auto unit = parameter.getLabel().trim();
        if (unit == "dB" || unit == "ms" || unit == "s" || unit == "Hz" || unit == "%")
            useUnitEntry (*this, unit);
        if (unit == "Hz")
            parseTypedValue = [this, parse = parseTypedValue] (const juce::String& text) -> std::optional<double> {
                if (text.trim().equalsIgnoreCase ("Off"))
                {
                    const auto low = spokenValue ? spokenValue (getMinimum()) : getTextFromValue (getMinimum());
                    if (low.equalsIgnoreCase ("Off")) return getMinimum();
                }
                return parse (text);
            };
    }
    knob.setRing (this, lane, offset, tokens::knob::ringHitWidth);
    knob.addKeyListener (this);
}

ParameterRing::~ParameterRing()
{
    cancelUserEdit();
    knob.removeKeyListener (this);
    knob.setRing (nullptr);
}

void ParameterRing::setStyle (Style s)
{
    style = s;
    if (style == Style::hairline)
        knob.setRing (this, tokens::knob::refined::ringLane, tokens::knob::refined::ringOffset, tokens::knob::ringHitWidth);
    else
        knob.setRing (this, lane, offset, tokens::knob::ringHitWidth);
    if (! colourSet)
        arcColour = style == Style::hairline ? colour::refinedRing : colour::text2;
    knob.repaint();
}

void ParameterRing::setColour (juce::Colour c)
{
    colourSet = true;
    arcColour = c;
    knob.repaint();
}

void ParameterRing::setBandScale (juce::NormalisableRange<double> scale, bool ringIsLowEnd)
{
    bandScale = scale;
    ringLow = ringIsLowEnd;
    knob.repaint();
}

double ParameterRing::onBandScale (double value)
{
    if (bandScale.has_value())
        return bandScale->convertTo0to1 (juce::jlimit (bandScale->start, bandScale->end, value));
    return knob.valueToProportionOfLength (juce::jlimit (knob.getMinimum(), knob.getMaximum(), value));
}

double ParameterRing::detentAt (int choice) const
{
    return choices > 1 ? static_cast<double> (choice) / (choices - 1) : 0.5;
}

juce::Range<double> ParameterRing::filled()
{
    if (isStepped())
        return {};
    if (fill == Fill::band)
    {
        // Between the two values on their shared scale; crossed, nothing lit.
        const double ring = onBandScale (getValue()), dial = onBandScale (knob.getValue());
        if (ringLow ? ring > dial : ring < dial)
            return {};
        return { std::min (ring, dial), std::max (ring, dial) };
    }
    const double at = valueToProportionOfLength (getValue());
    const double origin = fill == Fill::fromCentre ? 0.5 : 0.0;
    return { std::min (origin, at), std::max (origin, at) };
}

//==============================================================================
void ParameterRing::setLiveAmount (double fraction)
{
    const auto next = std::isfinite (fraction) ? juce::jlimit (0.0, 1.0, fraction) : 0.0;
    if (activity && juce::approximatelyEqual (*activity, next)) return;
    activity = next;
    knob.repaint();
}

void ParameterRing::paintHairline (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    namespace refined = tokens::knob::refined;
    const auto arc = [&] (float from, float to) {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        return path;
    };
    const bool lit = knob.isRingLit();
    g.setColour (staple::LookAndFeel::accent (knob, colour::structureLine).withAlpha (lit ? refined::ringTrackHoverAlpha : refined::ringTrackAlpha));
    g.strokePath (arc (angleOf (0.0), angleOf (1.0)), juce::PathStrokeType (refined::ringTrack));
    const auto lane = juce::PathStrokeType (refined::ringLane + (lit ? 1.0f : 0.0f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const auto onColour = staple::LookAndFeel::accent (knob, arcColour).withMultipliedAlpha (isEnabled() ? 1.0f : tokens::motion::disabledAlpha);
    const double at = isStepped() ? detentAt (juce::roundToInt (getValue()))
                      : fill == Fill::band ? onBandScale (getValue())
                                           : valueToProportionOfLength (getValue());
    if (isStepped())
    {
        // A small tick per choice on the track.
        for (int i = 0; i < choices; ++i)
        {
            const float angle = angleOf (detentAt (i));
            const auto p = centre.translated (radius * std::sin (angle), -radius * std::cos (angle));
            g.setColour (staple::LookAndFeel::accent (knob, colour::structureLine));
            g.fillEllipse (juce::Rectangle<float> (2.0f, 2.0f).withCentre (p));
        }
    }
    else
    {
        const auto span = filled();
        g.setColour (activity ? onColour.withMultipliedAlpha (lit ? 0.8f : 0.5f) : onColour);
        if (! juce::approximatelyEqual (span.getStart(), span.getEnd()))
            g.strokePath (arc (angleOf (span.getStart()), angleOf (span.getEnd())), lane);
        if (isEnabled() && fill == Fill::fromStart && liveAmount() > 0.0 && at > 0.0)
        {
            g.setColour (onColour);
            g.strokePath (arc (angleOf (0.0), angleOf (std::min (at, liveAmount()))), lane);
        }
    }
    // A dot at the value.
    const float end = angleOf (at);
    g.setColour (onColour);
    const float dot = refined::ringDot + (lit ? 2.0f : 0.0f);
    g.fillEllipse (juce::Rectangle<float> (dot, dot)
                       .withCentre (centre.translated (radius * std::sin (end), -radius * std::cos (end))));
}

void ParameterRing::paintRing (juce::Graphics& g, Knob&, juce::Point<float> centre, float inner, float outer)
{
    const float radius = (inner + outer) / 2.0f, width = outer - inner;
    if (style == Style::hairline)
    {
        paintHairline (g, centre, radius);
        // Its own focus ring, round the lane, while it has keyboard focus.
        if (hasKeyboardFocus (false))
            if (auto* staple = dynamic_cast<LookAndFeel*> (&getLookAndFeel()); staple != nullptr && staple->isFocusRingShown())
            {
                g.setColour (colour::focus);
                g.drawEllipse (juce::Rectangle<float> (2.0f * outer, 2.0f * outer).withCentre (centre).expanded (tokens::size::focusWidth),
                               tokens::size::focusWidth);
            }
        return;
    }
    const auto stroke = juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    const auto arc = [&] (float from, float to) {
        juce::Path path;
        path.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        return path;
    };

    // The lane, then the value over it. The knob dims both while it or the ring is disabled.
    g.setColour (knob.isRingLit() ? staple::LookAndFeel::accent (knob, arcColour).withAlpha (0.25f) : colour::knobRingLane);
    g.strokePath (arc (angleOf (0.0), angleOf (1.0)), stroke);
    const auto lit = arcColour.withMultipliedAlpha (isEnabled() ? tokens::knob::ringRangeAlpha : tokens::motion::disabledAlpha);
    const float stub = juce::degreesToRadians (tokens::knob::ringStubDegrees) / 2.0f;
    // Where the ring's own value sits on the sweep.
    const double at = isStepped() ? detentAt (juce::roundToInt (getValue()))
                      : fill == Fill::band ? onBandScale (getValue())
                                           : valueToProportionOfLength (getValue());
    if (isStepped())
    {
        // A detent per choice, the chosen one lit and longer.
        for (int i = 0; i < choices; ++i)
        {
            const float angle = angleOf (detentAt (i));
            const bool chosen = i == juce::roundToInt (getValue());
            g.setColour (chosen ? lit : colour::ringHint.withMultipliedAlpha (0.35f));
            const float half = chosen ? stub * 1.5f : stub / 2.0f;
            g.strokePath (arc (angle - half, angle + half), stroke);
        }
    }
    else
    {
        const auto span = filled();
        g.setColour (lit);
        if (! juce::approximatelyEqual (span.getStart(), span.getEnd()))
            g.strokePath (arc (angleOf (span.getStart()), angleOf (span.getEnd())), stroke);
        else
            g.strokePath (arc (angleOf (at) - stub, angleOf (at) + stub), stroke);
    }

    // The ▲▼ hint at the value, pointing along the ring.
    juce::Path hint;
    hint.addTriangle (-2.4f, -1.2f, 2.4f, -1.2f, 0.0f, -4.4f);
    hint.addTriangle (-2.4f, 1.2f, 2.4f, 1.2f, 0.0f, 4.4f);
    const float end = angleOf (at);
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
    if (! isEnabled())
        return;
    // A press on a stepped ring's lane picks the choice nearest it, and a drag goes on from there; with Alt on the face
    // it drags from the choice it holds.
    if (isStepped() && knob.isOnRing (e.position))
        startMouseDrag (e, DragAxis::vertical, choiceNearest (e.position));
    else
        startMouseDrag (e, getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag
                               ? DragAxis::horizontalVertical : DragAxis::vertical);
}

double ParameterRing::choiceNearest (juce::Point<float> position)
{
    const auto centre = knob.getFaceCentre();
    // Clockwise from 12 o'clock, as the sweep runs.
    const float angle = std::atan2 (position.x - centre.x, centre.y - position.y);
    const double proportion = juce::jlimit (0.0, 1.0, static_cast<double> (angle) / juce::degreesToRadians (tokens::knob::sweepDegrees) + 0.5);
    return static_cast<double> (juce::roundToInt (proportion * (choices - 1)));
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
    const double value = proportionOfLengthToValue (proportion);
    // A stepped ring snaps to the choices.
    return isStepped() ? static_cast<double> (juce::roundToInt (value)) : value;
}

juce::String ParameterRing::ringTitle() { return getTitle(); }

juce::String ParameterRing::ringValue() { return spokenValue != nullptr ? spokenValue (getValue()) : getTextFromValue (getValue()); }

juce::String ParameterRing::ringTextToType() { return textToType (getTextFromValue (getValue())); }

void ParameterRing::ringCommitTypedText (const juce::String& text)
{
    // KeyboardSlider's parse, set as one gesture (its begin and end change), as every typed value is.
    if (isInteractive() && commitTypedText (text))
        knob.ringChanged();
}

//==============================================================================
bool ParameterRing::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::F2Key)
        return isEnabled() && ringTakesAltDrag() && knob.editFromKeyboard (true);
    if (! KeyboardSlider::keyPressed (key)) return false;
    knob.showRingKeyFeedback();
    return true;
}

bool ParameterRing::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! mods.isAltDown() || ! isVisible() || ! isEnabled())
        return false;
    return keyPressed (juce::KeyPress (key.getKeyCode(), mods.withoutFlags (juce::ModifierKeys::altModifier), key.getTextCharacter()));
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
    knob.endRingKeyFeedback();
    knob.repaint();
}

void ParameterRing::valueChanged()
{
    knob.ringChanged();
}

void ParameterRing::enablementChanged()
{
    if (! isEnabled())
        cancelUserEdit();
    KeyboardSlider::enablementChanged();
    knob.ringChanged();
}

void ParameterRing::visibilityChanged()
{
    if (! isVisible())
        cancelUserEdit();
    KeyboardSlider::visibilityChanged();
    knob.ringChanged();
}

} // namespace staple
