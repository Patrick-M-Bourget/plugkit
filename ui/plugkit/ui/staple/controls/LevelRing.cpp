// Moved from comp1's plugin/LevelRing.cpp (comp1 at fb13add), in namespace staple.

#include "plugkit/ui/GlobalBypassFade.h"
#include "LevelRing.h"

#include "../Tokens.h"
#include "../LookAndFeel.h"

#include <algorithm>

namespace staple
{

namespace
{
// The knob's sweep, as angles clockwise from 12 o'clock (staple::Knob's).
float angleAt (double proportion)
{
    return juce::degreesToRadians (tokens::knob::sweepDegrees * (static_cast<float> (proportion) - 0.5f));
}

double bottomOf (const juce::RangedAudioParameter& scale) { return scale.getNormalisableRange().start; }
double topOf (const juce::RangedAudioParameter& scale) { return scale.getNormalisableRange().end; }
} // namespace

double LevelRing::floorOf (const juce::RangedAudioParameter& scale, Reading reading)
{
    return reading.fromTop ? 0.0 : bottomOf (scale);
}

double LevelRing::ceilingOf (const juce::RangedAudioParameter& scale, Reading reading)
{
    return reading.fromTop ? topOf (scale) - bottomOf (scale) : topOf (scale);
}

LevelRing::Placement LevelRing::aroundThreshold (Knob& knob, const juce::RangedAudioParameter& scale, std::function<double()> thresholdDb)
{
    return [&knob, &scale, thresholdOf = std::move (thresholdDb)] (double db) {
        const double bottom = bottomOf (scale), top = topOf (scale);
        const double threshold = juce::jlimit (bottom, top, thresholdOf());
        const double pointer = knob.valueToProportionOfLength (knob.getValue());
        db = juce::jlimit (bottom, top, db);
        if (db <= threshold)
            return threshold > bottom ? pointer * (db - bottom) / (threshold - bottom) : pointer;
        return pointer + (1.0 - pointer) * (db - threshold) / (top - threshold);
    };
}

LevelRing::LevelRing (Knob& k, const juce::RangedAudioParameter& s, Level l, Reading r, Placement p)
    : plugkit::ui::EditorTick::Client (k), knob (k), scale (s), level (std::move (l)), reading (r), placement (std::move (p)),
      floor (floorOf (s, r)), shown (floor)
{
    shownTo = filledTo();
}

double LevelRing::filledFrom() const
{
    if (! reading.fromTop)
        return 0.0;
    return scale.convertTo0to1 (static_cast<float> (topOf (scale) - shown));
}

double LevelRing::filledTo() const
{
    if (reading.fromTop)
        return 1.0;
    return placement != nullptr ? placement (shown) : scale.convertTo0to1 (static_cast<float> (shown));
}

void LevelRing::tick (double seconds)
{
    // A level fills up to the range's top; a reduction down to its bottom.
    const double raw = juce::jlimit (floor, ceilingOf (scale, reading), level (seconds));
    const double now = floor + (raw - floor) * plugkit::ui::GlobalBypassFade::signalActivity (knob);
    const bool moved = ! juce::exactlyEqual (now, shown);
    shown = now;
    // A Placement moves the fill under a steady level as the knob or its Threshold moves; the knob repaints for its
    // own value, but not for a Threshold set elsewhere.
    const double to = filledTo();
    if (! moved && (shown <= floor || juce::exactlyEqual (to, shownTo)))
        return;
    shownTo = to;
    knob.ringChanged();
}

void LevelRing::paintRing (juce::Graphics& g, Knob&, juce::Point<float> centre, float inner, float outer)
{
    const float radius = (inner + outer) / 2.0f, width = outer - inner;
    const juce::PathStrokeType stroke (width, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    const float alpha = knob.isEnabled() ? 1.0f : tokens::motion::disabledAlpha;

    juce::Path lane;
    lane.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, angleAt (0.0), angleAt (1.0), true);
    if (knob.getLook() == Knob::Look::refined)
    {
        namespace style = tokens::knob::refined;
        g.setColour (LookAndFeel::accent (knob, tokens::colour::structureLine).withAlpha (style::ringTrackAlpha * alpha));
        g.strokePath (lane, juce::PathStrokeType (style::ringTrack));
    }
    else
    {
        g.setColour (tokens::colour::knobRingLane.withMultipliedAlpha (alpha));
        g.strokePath (lane, stroke);
    }

    if (shown <= floor)
        return;
    const double from = filledFrom();
    const double to = filledTo();
    juce::Path filled;
    filled.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, angleAt (from), angleAt (to), true);
    g.setColour (reading.colour.withMultipliedAlpha (alpha));
    // A meter follows the same weight as the refined parameter ring. Its
    // signal colour and passive hit behaviour remain independent of the dial.
    if (knob.getLook() == Knob::Look::refined)
        g.strokePath (filled, juce::PathStrokeType (tokens::knob::refined::ringLane, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    else
        g.strokePath (filled, stroke);
}

} // namespace staple
