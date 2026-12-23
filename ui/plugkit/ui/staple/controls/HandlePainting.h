#pragma once

// The control handle, moved from comp1's plugin/HandlePainting.h (comp1 at fb13add), in namespace staple::handles. The
// point and range handles copied from eq1's plugin/display/HandlesLayer.h (eq1 at 9f171ae), listed in eq1#231.

#include "../Painting.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// How a display's drag handles draw, and the readout card a dragged handle shows. Three types, each for one role
// (design-system/components/Handles):
// - the control handle (Look, paint): one setting drawn on a graph, in curve-main at its display's radius, as comp1's
//   Threshold and Ratio on its Transfer Curve inset and Attack and Release on its Timing Response inset;
// - the point handle (PointState, pointStyle, paintPoint): one of several points on a display, each in its own colour
//   from the suite's palette (tokens::band), as eq1's Band handles;
// - the range handle (paintRangeHandle): the ▲▼ that drags a range up or down from a point, as eq1's Dynamic Range
//   Handle.
namespace handles
{
// The ring around a handle's disc, in px.
inline constexpr float ringWidth = 1.5f;
// How far the readout card sits from a handle's edge, in px.
inline constexpr float readoutGap = 8.0f;

struct Look
{
    float radius = 0.0f;
    bool selected = false; // focused or dragged: a white ring and a glow
    bool hovered = false;  // the pointer over it: grown x1.15
    float alpha = 1.0f;    // 1 while what it sets is on; down to offAlpha (callers' dimmed look) it turns to the off look
    juce::Colour accent {}; // Transparent uses the default control colour.
};

// The alpha at and below which a control handle is wholly in its off look.
inline constexpr float offAlpha = 0.4f;

// A control handle at centre in eq1's recipe (the point handle's, in curveMain): a disc of look.radius on a soft shadow,
// with a centred white sheen and a 1 px dark ring; x1.15 hovered; selected, x1.375 with a 2 px white ring and a glow in
// curveMain. Off (look.alpha), in curveMainOff with no glow.
void paint (juce::Graphics& g, juce::Point<float> centre, const Look& look);

// How far from its centre a control handle of radius can paint, its glow and shadow included: what a component
// painting one must hold.
float paintedReach (float radius);

// The readout card a dragged handle shows: title and value, above the handle at centre (of radius), or below it where
// above would leave the area's top, and kept across inside the area's width.
void paintReadout (juce::Graphics& g, juce::Point<float> centre, float radius, float areaWidth, const juce::String& title,
                   const juce::String& value, const juce::Component* owner = nullptr);
// Where the readout card of a dragged handle at centre (of radius) goes beside it rather than above it: level with it,
// kept inside area's height, readoutGap to its right, or to its left where the right would leave area; so the card
// never covers the handle.
juce::Rectangle<float> readoutBeside (juce::Point<float> centre, float radius, juce::Rectangle<float> area, const juce::String& title,
                                      const juce::String& value);

// The readout card, title and value, drawn at card.
void paintReadoutAt (juce::Graphics& g, juce::Rectangle<float> card, const juce::String& title, const juce::String& value);

// How a point handle is drawn now.
struct PointState
{
    bool selected = false;
    bool bypassed = false;     // what it marks is Bypassed, or has nothing to process
    float hover = 0.0f;        // 0 to 1, through the hover fade
    bool dragged = false;      // being dragged
    float globalBypass = 0.0f; // 0 to 1, through Global Bypass's fade
};
struct PointStyle
{
    float diameter = 0.0f;
    juce::Colour fill, ring;
    float ringWidth = 0.0f;
    float glowAlpha = 0.0f; // of the handle's colour, around a selected handle
    juce::DropShadow shadow;
};
// A flat 16 px dot in handleColour with a 1 px dark ring, x1.15 on hover; selected 22 px with a 2 px white ring and a 40 %
// glow; x1.15 while dragged. Bypassed, and every handle under Global Bypass, in bypassedColour at 85 % with no glow, a
// selected one's ring at 60 % white.
PointStyle pointStyle (const PointState& state, juce::Colour handleColour, juce::Colour bypassedColour);
// A point handle drawn at centre in style: its shadow, from shadows where the display starts on a whole device pixel
// (origin is its top left in the window, SoftShadowCache); a selected one's glow in handleColour; the dot, a centred white
// sheen gone at 70 % of its radius, and its ring.
void paintPoint (juce::Graphics& g, juce::Point<float> centre, const PointStyle& style, juce::Colour handleColour, SoftShadowCache& shadows,
                 juce::Point<float> origin);
// The Solo cue around a point handle of diameter at centre: a 2 px ring 5 px outside it, and a "Solo" pill above.
void paintSoloCue (juce::Graphics& g, juce::Point<float> centre, float diameter);

// A range handle at centre: two triangles, ▲ above ▼, in handleColour at alpha.
void paintRangeHandle (juce::Graphics& g, juce::Point<float> centre, juce::Colour handleColour, float alpha);
// A range handle's 18 x 26 px hit area around centre.
juce::Rectangle<float> rangeHandleArea (juce::Point<float> centre);
} // namespace handles

} // namespace staple
