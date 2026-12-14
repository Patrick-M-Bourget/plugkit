#pragma once

// New in plugkit (plugkit#372, after the + and - at the base of FabFilter Timeless 3's Feedback knob, which invert each
// side's feedback): two small toggles at a knob's base, left and right.

#include "IconButton.h"
#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace staple
{

// A pair of small IconButtons at a knob's lower left and lower right, just outside its face where the sweep's ends
// leave room, for a setting that comes in a left and a right (Feedback's Invert Left and Invert Right). The plugin adds
// left() and right() to the knob's parent, as it adds the knob, and calls place() whenever it lays the knob out; it
// attaches each to its parameter with attach(), or listens to them itself. Each is a toggle, lit while on.
class KnobSideButtons final
{
public:
    KnobSideButtons (const juce::String& leftName, const juce::String& rightName, Icon leftIcon = Icon::phaseInvert,
                     Icon rightIcon = Icon::phaseInvert);

    IconButton& left() { return leftButton; }
    IconButton& right() { return rightButton; }
    // Each button on its bool parameter.
    void attach (juce::RangedAudioParameter& leftParameter, juce::RangedAudioParameter& rightParameter);
    // Puts the two beside knob's base, in the knob's parent's coordinates.
    void place (const Knob& knob);
    // Where a button's centre goes for knob, in the knob's own coordinates.
    static juce::Point<float> centreFor (const Knob& knob, bool leftSide);
    void setLitColour (juce::Colour colour);

    static constexpr int side = 18;
    static constexpr float gap = 2.0f;

private:
    IconButton leftButton, rightButton;
    std::unique_ptr<juce::ButtonParameterAttachment> leftAttachment, rightAttachment;
};

} // namespace staple
