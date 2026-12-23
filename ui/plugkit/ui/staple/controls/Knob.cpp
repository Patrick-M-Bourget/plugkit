// Copied from eq1's plugin/staple/controls/Knob.cpp (eq1 at dbb1127), its base plugkit::ui::KeyboardSlider, and its
// Readout kept only while the knob shows and the pointer is over its face (or ring), not its shadow margin, as
// TipWatchdog::isPointerOver checks it, or on the Readout or the way between them (wayToReadout) while the pointer
// crosses it, not rests there (Knob::restOnWayChecks), keeping on that way the content it had as the pointer left the
// face or ring, and hiding another knob's as it shows; listed in eq1#231.

#include "Knob.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"
#include "../../ValueText.h"
#include "../Help.h"

#include "../Painting.h"
#include "../TipWatchdog.h"
#include "KnobTooltip.h"
#include "Overlay.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

namespace staple
{

namespace
{
namespace knobs = tokens::knob;

bool isSmall (float diameter) { return diameter <= knobs::small; }

// A power toggle's glyph across this much of the face, and the value arc's alpha while it is off.
constexpr float powerGlyphProportion = 0.42f, powerOffArcAlpha = 0.3f;

const juce::DropShadow& shadowFor (float diameter) { return isSmall (diameter) ? tokens::shadow::knobSmall : tokens::shadow::knob; }

// A position from 0 to 1 as an angle clockwise from 12 o'clock, in radians.
float angleOf (double proportion)
{
    return juce::degreesToRadians (knobs::sweepDegrees * (static_cast<float> (proportion) - 0.5f));
}

// The convex hull of points, as a closed path (Andrew's monotone chain).
juce::Path convexHull (std::vector<juce::Point<float>> points)
{
    std::sort (points.begin(), points.end(), [] (auto a, auto b) { return std::tie (a.x, a.y) < std::tie (b.x, b.y); });
    const auto cross = [] (auto o, auto a, auto b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    std::vector<juce::Point<float>> hull;
    for (int pass = 0; pass < 2; ++pass)
    {
        const auto start = hull.size();
        for (const auto p : points)
        {
            while (hull.size() >= start + 2 && cross (hull[hull.size() - 2], hull.back(), p) <= 0.0f)
                hull.pop_back();
            hull.push_back (p);
        }
        hull.pop_back(); // the next pass starts from it
        std::reverse (points.begin(), points.end());
    }
    juce::Path path;
    if (hull.size() < 3)
        return path;
    path.startNewSubPath (hull.front());
    for (size_t i = 1; i < hull.size(); ++i)
        path.lineTo (hull[i]);
    path.closeSubPath();
    return path;
}

// The way the pointer takes from a knob's hit area (the circle of its face, or of its ring's outer edge) to its
// Readout (card), both in one component's coordinates: the convex hull of the circle and the card, so every straight
// path from the circle onto the card stays on it. Beside the circle, it reaches out only between the points where the
// lines from the card's corners touch the circle: when the card is wider than the circle, those are on the circle's
// far side of its centre, and the way reaches out beside the circle level with its centre too.
juce::Path wayToReadout (juce::Point<float> centre, float radius, juce::Rectangle<float> card)
{
    constexpr int samples = 64; // round the circle; the slivers this cuts off its edge are the knob's own
    const auto onCircle = [&] (float angle) { return centre + juce::Point<float> (std::cos (angle), std::sin (angle)) * radius; };
    std::vector<juce::Point<float>> points;
    for (int i = 0; i < samples; ++i)
        points.push_back (onCircle (juce::MathConstants<float>::twoPi * static_cast<float> (i) / static_cast<float> (samples)));
    for (const auto corner : { card.getTopLeft(), card.getTopRight(), card.getBottomLeft(), card.getBottomRight() })
    {
        points.push_back (corner);
        // Where the lines from the corner touch the circle, exactly.
        const float distance = corner.getDistanceFrom (centre);
        if (distance <= radius)
            continue;
        const float towardCorner = std::atan2 (corner.y - centre.y, corner.x - centre.x);
        const float spread = std::acos (radius / distance);
        points.push_back (onCircle (towardCorner - spread));
        points.push_back (onCircle (towardCorner + spread));
    }
    return convexHull (std::move (points));
}
} // namespace

Knob::Knob (float d, const juce::String& name) : plugkit::ui::KeyboardSlider (name), diameter (d)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupMenuEnabled (false);
    setHasFocusOutline (true);
}

Knob::~Knob() = default;

int Knob::getIdealSize() const
{
    const auto& shadow = shadowFor (diameter);
    float margin = static_cast<float> (shadow.radius + shadow.offset.y);
    if (look == Look::refined)
        margin = std::max (endDotRadius() - getFaceRadius() + knobs::refined::endDot / 2.0f, knobs::refined::hoverGlow);
    if (ring != nullptr)
        margin = std::max (margin, ringReach());
    if (hasEndLabels())
    {
        // Room for each end's mark round its centre, on both axes, as the face is centred in the square.
        const float r = getFaceRadius();
        const auto offset = endLabelCentre (true) - getFaceCentre();
        margin = std::max ({ margin, std::abs (offset.x) + endLabelWidth / 2.0f - r, std::abs (offset.y) + endLabelHeight / 2.0f - r });
    }
    return static_cast<int> (std::ceil (diameter + 2.0f * margin));
}

// Compact readings use the primary parameter even while the outer lane is lit.
void Knob::setNumericFace (std::function<juce::String (double)> format)
{
    setGlyph (std::nullopt);
    paintFaceContent = [this, formatValue = std::move (format)] (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink) {
        const auto reading = formatValue (getValue());
        // Keep a bar count together above "dotted" or "triplet".
        const int split = reading.lastIndexOfChar (' ');
        const auto number = split < 0 ? reading : reading.substring (0, split);
        const auto unit = split < 0 ? juce::String() : reading.substring (split + 1);
        auto faceFont = numericFaceFont (getDiameter(), area.getWidth());
        const float size = faceFont.getHeightInPoints();
        const auto centre = area.getCentre();
        // dB shares the number's centre axis. Allow five clear pixels between
        // the visible digits and unit, accounting for their different ascents.
        const bool db = unit == "dB";
        const float shift = unit.isEmpty() ? 0.0f : (db ? 6.5f : 5.0f);
        g.setColour (ink);
        const auto width = juce::GlyphArrangement::getStringWidth (faceFont, number);
        if (width > area.getWidth() - 2)
            faceFont.setHorizontalScale ((area.getWidth() - 2) / width);
        g.setFont (faceFont);
        g.drawText (number, area.withHeight (size + 2).withCentre (centre.translated (0, -shift)), juce::Justification::centred, false);
        if (unit.isNotEmpty())
        {
            const float unitOffset = db ? std::max (9.0f, size / 2) : size / 2;
            g.setColour (ink.withMultipliedAlpha (db ? 0.68f : 0.78f));
            g.setFont (staple::font (staple::tokens::size::fs1, staple::Weight::medium).withExtraKerningFactor (db ? 0.04f : 0.0f));
            g.drawText (unit, area.withHeight (tokens::size::fs1 + 2).withCentre (centre.translated (0, unitOffset)), juce::Justification::centred, false);
        }
    };
}

void Knob::setDecibelFace()
{
    setNumericFace ( [] (double db) { return plugkit::ui::valueText::signedDb (db); });
}

void Knob::setLook (Look l)
{
    look = l;
    repaint();
}

void Knob::setGlyph (std::optional<Icon> g)
{
    glyph = g;
    repaint();
}

void Knob::setHovered (bool over)
{
    if (over == hovered)
        return;
    const bool wasLit = isLit();
    hovered = over;
    if (wasLit != isLit())
        litChanged();
}

float Knob::endDotRadius() const
{
    const float outside = ring != nullptr ? ringOffset + ringWidth / 2.0f : 0.0f;
    return getFaceRadius() + outside + knobs::refined::endDotGap;
}

void Knob::setArcColour (juce::Colour colour)
{
    arcColour = colour;
    repaint();
}

void Knob::setBipolar (bool b)
{
    bipolar = b;
    repaint();
}

void Knob::setArcOrigin (double value)
{
    arcOrigin = value;
    repaint();
}

void Knob::setRing (RingHandler* handler, float width, float offset, float hitWidth)
{
    endKeyFeedback();
    ringHitWidth = hitWidth;
    ring = handler;
    ringHovered = ringDragging = readoutOnRing = false;
    ringWidth = width;
    ringOffset = offset;
    repaint();
}

void Knob::ringChanged()
{
    // A switch, preset or host edit can remove the ring during a gesture.
    if (ring && ! ring->isInteractive() && (ringHovered || ringDragging || isTooltipOnRing()))
    {
        ringHovered = ringDragging = readoutOnRing = false;
        ring->ringHover (*this, false);
        endKeyFeedback();
        hideTooltip();
        litChanged();
    }
    if (tooltip != nullptr && isTooltipOnRing())
        tooltip->refresh();
    repaint();
}

void Knob::setPowerToggle (std::function<bool()> isOn, std::function<void (bool)> setOn, juce::String stage)
{
    powerStage = std::move (stage);
    powerIsOn = std::move (isOn);
    powerSetOn = std::move (setOn);
    powerPress.reset();
    repaint();
}

juce::Rectangle<float> Knob::wheelPowerBounds() const
{
    const float side = juce::jlimit (22.0f, 28.0f, diameter * 0.25f);
    const float rise = juce::jlimit (15.0f, 24.0f, diameter * 0.18f);
    return juce::Rectangle<float> (side, side).withCentre (getFaceCentre().translated (0.0f, -rise));
}

void Knob::togglePower()
{
    if (! hasPowerToggle())
        return;
    powerSetOn (! powerIsOn());
    repaint();
}

void Knob::setEndLabels (EndLabel lowest, EndLabel highest)
{
    lowestLabel = std::move (lowest);
    highestLabel = std::move (highest);
    repaint();
}

juce::Point<float> Knob::endLabelCentre (bool low) const
{
    // Under the sweep's end, just below the face, so the mark reads as the end's without touching the rim.
    const float r = getFaceRadius();
    return getFaceCentre().translated ((low ? -1.0f : 1.0f) * r * 0.78f, r + endLabelGap);
}

void Knob::paintEndLabels (juce::Graphics& g) const
{
    g.setFont (font (staple::tokens::size::arcEndpoint, Weight::medium));
    for (const bool low : { true, false })
    {
        const auto& mark = low ? lowestLabel : highestLabel;
        if (mark.isEmpty())
            continue;
        const auto area = juce::Rectangle<float> (endLabelWidth, endLabelHeight).withCentre (endLabelCentre (low));
        if (mark.icon.has_value())
            drawIcon (g, *mark.icon, area.withSizeKeepingCentre (endLabelHeight, endLabelHeight), tokens::colour::text3);
        else
        {
            g.setColour (tokens::colour::text3);
            g.drawText (mark.text, area, juce::Justification::centred, false);
        }
    }
}

juce::Point<float> Knob::getFaceCentre() const { return getLocalBounds().toFloat().getCentre(); }

bool Knob::isOnRing (juce::Point<float> position) const
{
    return isInRingLane (position) && ring->isInteractive();
}

bool Knob::isInRingLane (juce::Point<float> position) const
{
    if (ring == nullptr)
        return false;
    const float distance = position.getDistanceFrom (getFaceCentre());
    return distance > getFaceRadius() + 1.0f && distance <= hitRadius();
}

bool Knob::isOnRingAsHit (const juce::MouseEvent& e) const { return isOnRing (e.position.roundToInt().toFloat()); }

float Knob::hitRadius() const { return getFaceRadius() + (ring != nullptr ? ringReach() : 0.0f); }

float Knob::arcRadius() const
{
    return getFaceRadius() - std::max (knobs::arcInset, std::round (diameter * knobs::arcInsetProportion));
}

float Knob::arcStartProportion()
{
    if (arcOrigin.has_value())
        return static_cast<float> (valueToProportionOfLength (juce::jlimit (getMinimum(), getMaximum(), *arcOrigin)));
    return bipolar ? 0.5f : 0.0f;
}

//==============================================================================
void Knob::paintOuterRing (juce::Graphics& g, juce::Point<float> centre, float r)
{
    if (ring != nullptr)
    {
        const bool independent = ! isEnabled() && ringEnabled();
        if (independent) g.endTransparencyLayer();
        ring->paintRing (g, *this, centre, r + ringOffset - ringWidth / 2.0f, r + ringOffset + ringWidth / 2.0f);
        if (independent) g.beginTransparencyLayer (tokens::motion::disabledAlpha);
    }
}

void Knob::paint (juce::Graphics& g)
{
    if (look == Look::refined)
    {
        paintRefined (g);
        return;
    }
    if (! isEnabled())
        g.beginTransparencyLayer (tokens::motion::disabledAlpha);

    const auto centre = getFaceCentre();
    const float r = getFaceRadius();
    paintOuterRing (g, centre, r);

    // The face, inset 1 px, on its shadow, lit from 12 % below its top.
    const auto face = juce::Rectangle<float> (diameter, diameter).withCentre (centre).reduced (1.0f);
    const auto strokes = knobStrokes (diameter);
    drawKnobFace (g, face, shadowFor (diameter), strokes.rim,
                  isSmall (diameter) ? tokens::colour::knobRimSmall : tokens::colour::knobRim);

    // The value arc, from its origin, on a wider translucent stroke as its glow.
    if (isEnabled())
    {
        float from = angleOf (arcStartProportion());
        float to = angleOf (valueToProportionOfLength (getValue()));
        if (to < from)
            std::swap (from, to);
        to = std::max (to, from + juce::degreesToRadians (knobs::originStubDegrees));
        const float radius = arcRadius();
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        const auto stroke = [&] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        const float powerAlpha = isPowerOn() ? 1.0f : powerOffArcAlpha;
        g.setColour (arcColour.withMultipliedAlpha (knobs::arcGlowAlpha * powerAlpha));
        g.strokePath (arc, stroke (strokes.arc + 2.0f * strokes.arcGlow));
        g.setColour (arcColour.withMultipliedAlpha (powerAlpha));
        g.strokePath (arc, stroke (strokes.arc));
    }

    if (hasPowerToggle())
    {
        const float side = std::round (diameter * powerGlyphProportion);
        drawIcon (g, Icon::power, wheelFace ? wheelPowerBounds().reduced (5.0f) : juce::Rectangle<float> (side, side).withCentre (centre),
                  isPowerOn() && isEnabled() ? arcColour : tokens::colour::text3);
    }
    if (hasEndLabels())
        paintEndLabels (g);

    if (! isEnabled())
        g.endTransparencyLayer();
}

void Knob::paintRefined (juce::Graphics& g)
{
    namespace refined = knobs::refined;
    if (! isEnabled())
        g.beginTransparencyLayer (tokens::motion::disabledAlpha);

    const auto centre = getFaceCentre();
    const float r = getFaceRadius();
    const bool lit = isEnabled() && faceHighlighted();

    const auto ink = staple::LookAndFeel::ink (*this, arcColour);
    // The end dots, each side of the sweep.
    const auto light = staple::LookAndFeel::accent (*this, rimColour.value_or (tokens::colour::structureLit));
    const auto rim = rimColour || light != tokens::colour::structureLit
                         ? staple::LookAndFeel::surface (*this, tokens::colour::refinedFaceEdge).interpolatedWith (light, 0.40f)
                         : tokens::colour::structure;
    if (endDots)
    {
        g.setColour (rim);
        for (const float side : { -1.0f, 1.0f })
        {
            const float angle = juce::degreesToRadians (side * refined::endDotDegrees);
            const float distance = endDotRadius();
            g.fillEllipse (juce::Rectangle<float> (refined::endDot, refined::endDot)
                               .withCentre (centre.translated (distance * std::sin (angle), -distance * std::cos (angle))));
        }
    }

    paintOuterRing (g, centre, r);

    // The face: flat navy, lit from its top, its rim inside its edge; lit, a soft glow round it.
    const auto face = juce::Rectangle<float> (diameter, diameter).withCentre (centre);
    if (lit)
        for (int i = 3; i >= 1; --i)
        {
            const float spread = refined::hoverGlow * static_cast<float> (i) / 3.0f;
            g.setColour (light.withMultipliedAlpha (refined::hoverGlowAlpha / 4.0f));
            g.fillEllipse (face.expanded (spread));
        }
    juce::ColourGradient gradient (staple::LookAndFeel::surface (*this, tokens::colour::refinedFaceTop), face.getCentreX(), face.getY() + 0.15f * face.getHeight(),
                                   staple::LookAndFeel::surface (*this, tokens::colour::refinedFaceEdge), face.getCentreX(), face.getY() + 1.1f * face.getHeight(), true);
    gradient.addColour (0.6, staple::LookAndFeel::surface (*this, tokens::colour::refinedFaceMid));
    g.setGradientFill (gradient);
    g.fillEllipse (face);
    g.setColour (lit ? rim.interpolatedWith (light, 0.65f) : rim);
    g.drawEllipse (face.reduced (refined::rim / 2.0f), refined::rim);

    // The value arc, thin and inset, with no glow and no track.
    const float arcWidth = diameter >= refined::wheel ? refined::arcWheel : diameter >= refined::medium ? refined::arcMedium : refined::arc;
    if (isEnabled())
    {
        float from = angleOf (arcStartProportion());
        float to = angleOf (valueToProportionOfLength (getValue()));
        if (to < from)
            std::swap (from, to);
        to = std::max (to, from + juce::degreesToRadians (knobs::originStubDegrees));
        const float radius = r - refined::arcInset - arcWidth / 2.0f;
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
        g.setColour (ink.withMultipliedAlpha (isPowerOn() ? 1.0f : powerOffArcAlpha));
        g.strokePath (arc, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // The glyph, in the arc's colour; a power toggle's (its own glyph unless one is set) in text3 while off.
    if (paintFaceContent && ! hasPowerToggle())
    {
        const juce::Graphics::ScopedSaveState saved (g);
        paintFaceContent (g, face.reduced (refined::arcInset + arcWidth + 2.0f), ink);
    }
    else if (glyph.has_value() || hasPowerToggle())
    {
        const auto icon = hasPowerToggle() ? Icon::power : *glyph;
        const float side = diameter * refined::glyph;
        const auto& path = pathOf (icon);
        const auto grid = gridOf (icon);
        const auto area = wheelFace && hasPowerToggle() ? wheelPowerBounds().reduced (5.0f)
                                                        : juce::Rectangle<float> (side, side).withCentre (centre);
        const auto fit = juce::RectanglePlacement (juce::RectanglePlacement::centred).getTransformToFit (grid, area);
        g.setColour (isPowerOn() ? ink.withMultipliedAlpha (refined::glyphAlpha) : tokens::colour::text3);
        g.strokePath (path, juce::PathStrokeType (refined::glyphStroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), fit);
    }
    if (hasEndLabels())
        paintEndLabels (g);

    if (! isEnabled())
        g.endTransparencyLayer();
}

bool Knob::hitTest (int x, int y)
{
    const auto p = juce::Point<int> (x, y).toFloat();
    return p.getDistanceFrom (getFaceCentre()) <= getFaceRadius() || isOnRing (p);
}

//==============================================================================
void Knob::mouseEnter (const juce::MouseEvent& e)
{
    mouseMove (e); // Resolve the lane before lighting the face or opening a readout.
    setHovered (true);
    if (isEnabled() || ringHovered)
        showTooltip();
}

void Knob::mouseMove (const juce::MouseEvent& e)
{
    endKeyFeedback();
    const bool over = ringEnabled() && isOnRingAsHit (e);
    if (over != ringHovered)
    {
        ringHovered = over;
        ring->ringHover (*this, over);
        litChanged();
    }
    // Only here, on the face or ring: off them, the Readout keeps the content (and so the size, and the way to it) it had
    // as the pointer left.
    if (over != readoutOnRing)
    {
        readoutOnRing = over;
        if (tooltip != nullptr)
            tooltip->refresh();
    }
}

void Knob::mouseExit (const juce::MouseEvent& e)
{
    setHovered (false);
    if (ringHovered)
    {
        ringHovered = false;
        if (ring != nullptr)
            ring->ringHover (*this, false);
        litChanged();
    }
    if (! isMouseDragging() && ! ringDragging)
        hideTooltipUnlessHovered (e.getScreenPosition());
}

void Knob::cancelUserEdit()
{
    KeyboardSlider::cancelUserEdit();
    if (auto* outer = dynamic_cast<plugkit::ui::KeyboardSlider*> (ring))
        outer->cancelUserEdit();
    ringDragging = false;
    powerPress.reset();
    hideTooltip();
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // JUCE can deliver the rest of a wheel gesture here after a mode change
    // removed its ring. A point outside both current targets belongs to neither.
    const auto point = e.position.roundToInt();
    if (isScrollWheelEnabled() && hitTest (point.x, point.y) && ! ringDragging && ! isMouseDragging() && ! (tooltip && tooltip->isEditing()))
    {
        const bool outer = isInRingLane (point.toFloat()) || (ring && e.mods.isAltDown());
        auto* target = outer ? dynamic_cast<plugkit::ui::KeyboardSlider*> (ring) : this;
        // Never let a disabled, hidden or meter-only ring adjust the face.
        if (target && (outer ? ringEnabled() && ring->isInteractive() && ring->ringTakesAltDrag() : isEnabled() && canEditFace()) && target->applyWheelStep (e, wheel))
        {
            showKeyFeedback (outer ? KeyFeedback::ring : KeyFeedback::face);
            return;
        }
    }
    juce::Component::mouseWheelMove (e, wheel);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    // A separately enabled parameter ring (Hold in Auto) can outlive face editing.
    const bool outer = isOnRingAsHit (e) || (ring && e.mods.isAltDown() && ring->ringTakesAltDrag());
    if (! e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || (outer ? ! ringEnabled() : ! isEnabled()))
        return;
    endKeyFeedback();
    // A forwarded press on a meter must never fall through to the face drag.
    if (ring && ! ring->isInteractive() && (isInRingLane (e.position) || e.mods.isAltDown()))
        return;
    // On the ring, or Alt held on the face of a knob whose ring takes it.
    if (outer)
    {
        ringDragging = true;
        readoutOnRing = true;
        ring->ringMouseDown (*this, e);
        showTooltip();
        litChanged();
        return;
    }
    powerPress.reset();
    // Only the glyph toggles power. Wait for real travel before opening an amount gesture.
    if (hasPowerToggle() && (wheelFace ? wheelPowerBounds().contains (e.position)
                                      : e.position.getDistanceFrom (getFaceCentre()) <= std::max (14.0f, diameter * 0.25f)))
    {
        if (e.getNumberOfClicks() == 1)
            powerPress = e.position;
    }
    else if (canEditFace())
        startMouseDrag (e);
    showTooltip();
    litChanged();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (ringDragging)
    {
        ring->ringMouseDrag (*this, e);
        return;
    }
    if (powerPress.has_value())
    {
        // Moved past the slop: a drag of the amount, not a click on the power toggle.
        if (e.position.getDistanceFrom (*powerPress) <= powerClickSlop)
            return;
        if (canEditFace())
            startMouseDrag (e.withNewPosition (*powerPress));
        powerPress.reset();
    }
    if (canEditFace())
        continueMouseDrag (e);
}

double draggedAlongRange (juce::Slider& slider, double from, float pixels, bool fine)
{
    const double proportion = slider.valueToProportionOfLength (from) + pixels / (fine ? knobs::fineDragPixels : knobs::dragPixels);
    return slider.proportionOfLengthToValue (juce::jlimit (0.0, 1.0, proportion));
}

double Knob::valueDraggedBy (double from, float pixels, bool fine) { return draggedAlongRange (*this, from, pixels, fine); }

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (ringDragging)
    {
        ringDragging = false;
        ring->ringMouseUp (*this, e);
        if (tooltip != nullptr)
            tooltip->refresh();
    }
    endMouseDrag();
    if (ring != nullptr && hovered)
        mouseMove (e);
    if (powerPress.has_value() && hasPowerToggle() && isEnabled() && e.position.getDistanceFrom (*powerPress) <= powerClickSlop)
        togglePower();
    powerPress.reset();
    if (! isMouseOver (true))
        hideTooltipUnlessHovered (e.getScreenPosition());
    litChanged();
}

void Knob::litChanged()
{
    if (look != Look::refined)
        return;
    repaint();
    if (onLitChange != nullptr)
        onLitChange();
}

bool Knob::keyPressed (const juce::KeyPress& key)
{
    if (hasPowerToggle() && isEnabled() && (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey))
    {
        togglePower();
        return true;
    }
    if (! canEditFace()) return false;
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::F2Key)
        return editFromKeyboard (false);
    if (! plugkit::ui::KeyboardSlider::keyPressed (key)) return false;
    // Numeric faces already show the changing value.
    if (! paintFaceContent || hasPowerToggle())
        showKeyFeedback (KeyFeedback::face);
    else
        endKeyFeedback();
    return true;
}

void Knob::focusLost (FocusChangeType cause)
{
    plugkit::ui::KeyboardSlider::focusLost (cause);
    endKeyFeedback();
}

void Knob::valueChanged()
{
    if (tooltip != nullptr)
        tooltip->refresh();
    repaint();
}

void Knob::enablementChanged()
{
    if (! isEnabled())
    {
        endMouseDrag();
        hideTooltip();
    }
    plugkit::ui::KeyboardSlider::enablementChanged();
    repaint();
}

void Knob::parentHierarchyChanged()
{
    if (! isShowing())
        hideTooltip();
    plugkit::ui::KeyboardSlider::parentHierarchyChanged();
}

//==============================================================================
juce::String Knob::tooltipTitle() const
{
    if (isTooltipOnRing())
        return ring->ringTitle();
    return getTitle().isNotEmpty() ? getTitle() : getName();
}

juce::String Knob::tooltipValue()
{
    if (isTooltipOnRing())
        return ring->ringValue();
    return spokenValue != nullptr ? spokenValue (getValue()) : getTextFromValue (getValue());
}

bool Knob::isTooltipShown() const { return tooltip != nullptr && tooltip->isVisible() && tooltip->getParentComponent() != nullptr; }

void Knob::showTooltip()
{
    auto& layer = overlayLayerFor (*this);
    if (&layer == this || ! isShowing())
        return;
    if (tooltip == nullptr)
        tooltip = std::make_unique<KnobTooltip> (*this);
    if (tooltip->getParentComponent() != &layer)
        layer.addChildComponent (*tooltip);
    tooltip->refresh();
    if (! tooltip->isVisible())
        tooltip->appear();
    // One Knob Readout at a time on the layer: another knob's, kept on the way to it across this knob, goes, unless a
    // value is being typed into it.
    for (auto* child : layer.getChildren())
        if (auto* other = dynamic_cast<KnobTooltip*> (child); other != nullptr && other != tooltip.get() && other->isVisible() && ! other->isEditing())
            other->disappear();
}

void Knob::hideTooltipUnlessHovered (juce::Point<int> screenPosition)
{
    if (tooltip == nullptr || tooltip->isEditing())
        return;
    // Over the face (or the ring), not the shadow margin round it: JUCE sends the exit as the pointer leaves the face,
    // usually still inside the knob's bounds, and the knob hears nothing more. A hidden knob or parent sends one inside
    // them too. On the way to the Readout, in the margin or over the label, the pointer is crossing to the Readout.
    const auto pointer = screenPosition.toFloat();
    if (isOverKnobOrReadout (pointer) || (isEnabled() && isOnWayToReadout (pointer)))
        return;
    hideTooltip();
}

bool Knob::isOverKnobOrReadout (juce::Point<float> screenPosition)
{
    return ((isEnabled() || (ringHovered && ringEnabled())) && TipWatchdog::isPointerOver (*this, screenPosition))
           || (tooltip != nullptr && TipWatchdog::isPointerOver (*tooltip, screenPosition));
}

const juce::Component* Knob::pointerHelpTarget() const
{
    if (isTooltipOnRing())
        if (auto* control = dynamic_cast<const juce::Component*> (ring); control && helpTextOf (*control).isNotEmpty())
            return control;
    return this;
}

bool Knob::editFromKeyboard (bool onRing)
{
    if (onRing && (! ring || ! ring->ringAcceptsTypedText() || ! ring->isInteractive()))
        return false;
    if (! showKeyFeedback (onRing ? KeyFeedback::ring : KeyFeedback::face))
        return false;
    auto* origin = juce::Component::getCurrentlyFocusedComponent();
    if (origin != this && origin != dynamic_cast<juce::Component*> (ring))
        origin = nullptr;
    tooltip->startEditing (origin);
    return tooltip->isEditing();
}

bool Knob::showKeyFeedback (KeyFeedback target)
{
    if (! isShowing() || (target == KeyFeedback::ring ? ! ringEnabled() : ! isEnabled())
        || isMouseDragging() || ringDragging || (tooltip && tooltip->isEditing()))
        return false;
    keyFeedback = target;
    keyUntil = juce::Time::getMillisecondCounterHiRes() + 1000.0;
    showTooltip();
    if (! isTooltipShown()) keyFeedback = KeyFeedback::none;
    litChanged();
    return keyFeedback != KeyFeedback::none;
}

void Knob::endKeyFeedback()
{
    // Opening a field transfers focus to it. Keep its original target lit
    // while the pointer crosses the other part of the control.
    if (keyFeedback == KeyFeedback::none || (tooltip && tooltip->isEditing())) return;
    keyFeedback = KeyFeedback::none;
    if (tooltip)
    {
        if (hovered) tooltip->refresh();
        else hideTooltip();
    }
    litChanged();
}

void Knob::watchTooltip (juce::Point<float> pointer)
{
    if (keyFeedback != KeyFeedback::none)
    {
        if (juce::Time::getMillisecondCounterHiRes() < keyUntil) return;
        endKeyFeedback();
    }
    if (isMouseButtonDown() || tooltip == nullptr || tooltip->isEditing())
    {
        wayRestAt.reset();
        return;
    }
    // The way keeps the Readout while the pointer crosses it: once the pointer rests there, it isn't crossing.
    const auto at = pointer.roundToInt();
    if (! isOverKnobOrReadout (at.toFloat()) && isEnabled() && isOnWayToReadout (at.toFloat()))
    {
        wayRestChecks = wayRestAt == at ? wayRestChecks + 1 : 0;
        wayRestAt = at;
        if (wayRestChecks >= restOnWayChecks)
            hideTooltip();
        return;
    }
    wayRestAt.reset();
    hideTooltipUnlessHovered (at);
}

juce::Rectangle<float> Knob::faceArea() const
{
    const float r = getFaceRadius();
    return juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (getFaceCentre());
}

bool Knob::isOnWayToReadout (juce::Point<float> screenPosition)
{
    auto* layer = tooltip != nullptr ? tooltip->getParentComponent() : nullptr;
    if (layer == nullptr || ! tooltip->isVisible() || ! isShowing())
        return false;
    const auto centre = layer->getLocalPoint (this, getFaceCentre());
    const float radius = layer->getLocalPoint (this, getFaceCentre().translated (hitRadius(), 0.0f)).getDistanceFrom (centre);
    const auto way = wayToReadout (centre, radius, tooltip->getBounds().toFloat());
    return TipWatchdog::isPointerWithin (*layer, way, screenPosition);
}

void Knob::hideTooltip()
{
    wayRestAt.reset();
    if (tooltip != nullptr)
        tooltip->disappear();
}

} // namespace staple
