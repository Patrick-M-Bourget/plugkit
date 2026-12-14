#pragma once

// New in plugkit (plugkit#368, after FabFilter Timeless 3's Stereo Width): a control drawn only as an arc.

#include "Knob.h"

namespace staple
{

// A slider drawn as an arc on a circle's side, with no face: a hairline track from its lowest to its highest end, the
// value as an arc from the lowest end in its accent (curveMain unless set), a soft glow round it while hovered or
// dragged, and a word or icon at each end (MONO and STEREO). It hugs a knob, its circle round the knob's face, so a
// Width sits beside Mix as one group without a face of its own. It is a Knob in all else: a vertical drag covers its
// range (Shift fine), a double-click resets it, the arrow keys step it, its name and value show in its Knob Readout,
// and a screen reader reads it as a slider.
//
// Angles are clockwise from 12 o'clock in degrees, from the lowest end to the highest (215 to 325: up the knob's left
// side). It takes presses only on a band hitWidth wide along the arc, so the knob inside it keeps its face's presses.
class ArcSlider final : public Knob
{
public:
    ArcSlider (float radius, float fromDegrees, float toDegrees, const juce::String& name = {});

    float getRadius() const { return getFaceRadius(); }
    float fromDegrees() const { return from; }
    float toDegrees() const { return to; }
    // The words or icons at the two ends, drawn just outside them.
    void setEndMarks (EndLabel lowest, EndLabel highest);
    // Where an end's mark is centred, in the slider's coordinates.
    juce::Point<float> endMarkCentre (bool low) const;
    // The angle (radians, clockwise from 12 o'clock) the value reaches.
    float valueAngle() const;
    // Whether position (in its coordinates) is on its band.
    bool isOnArc (juce::Point<float> position) const;
    // The side of the square it needs round its circle's centre: the band and its end marks.
    int idealSize() const;

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    static constexpr float hitWidth = 14.0f, track = 1.0f, valueWidth = 2.5f, glowWidth = 7.0f, markGap = 15.0f,
                           markWidth = 40.0f, markHeight = 10.0f;

private:
    float from, to;
    EndLabel lowestMark, highestMark;
    bool hovered = false;
};

} // namespace staple
