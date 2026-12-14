// New in plugkit (plugkit#372): two small toggles at a knob's base.

#include "KnobSideButtons.h"

namespace staple
{

KnobSideButtons::KnobSideButtons (const juce::String& leftName, const juce::String& rightName, Icon leftIcon, Icon rightIcon)
    : leftButton (leftName, leftIcon), rightButton (rightName, rightIcon)
{
    for (auto* b : { &leftButton, &rightButton })
    {
        b->setClickingTogglesState (true);
        b->setIconSize (12.0f);
    }
}

void KnobSideButtons::attach (juce::RangedAudioParameter& l, juce::RangedAudioParameter& r)
{
    leftAttachment = std::make_unique<juce::ButtonParameterAttachment> (l, leftButton);
    rightAttachment = std::make_unique<juce::ButtonParameterAttachment> (r, rightButton);
}

juce::Point<float> KnobSideButtons::centreFor (const Knob& knob, bool leftSide)
{
    // Below the face's sides, level with its lower edge, just clear of the rim: where the sweep's ends leave a gap.
    const auto centre = knob.getFaceCentre();
    const float r = knob.getFaceRadius();
    const float across = r * 0.85f + static_cast<float> (side) / 2.0f + gap;
    const float down = r * 0.75f;
    return centre.translated (leftSide ? -across : across, down);
}

void KnobSideButtons::place (const Knob& knob)
{
    for (const bool leftSide : { true, false })
    {
        const auto at = knob.getPosition().toFloat() + centreFor (knob, leftSide);
        (leftSide ? leftButton : rightButton).setBounds (juce::Rectangle<int> (side, side).withCentre (at.roundToInt()));
    }
}

void KnobSideButtons::setLitColour (juce::Colour colour)
{
    leftButton.setLitColour (colour);
    rightButton.setLitColour (colour);
}

} // namespace staple
