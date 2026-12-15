#include "LinkedDrag.h"

namespace staple
{

LinkedDrag::LinkedDrag (juce::Slider& l, juce::Slider& f, juce::RangedAudioParameter& parameter, double r)
    : lead (l), follow (f), followParameter (parameter), ratio (r)
{
    jassert (ratio > 0.0);
    lead.addMouseListener (this, true);
    lead.addListener (this);
}

LinkedDrag::~LinkedDrag()
{
    finish();
    lead.removeListener (this);
    lead.removeMouseListener (this);
}

void LinkedDrag::mouseDown (const juce::MouseEvent& e)
{
    finish();
    if (! e.mods.isAltDown() || ! e.mods.isLeftButtonDown())
        return;
    leadStart = lead.getValue();
    followStart = follow.getValue();
    followParameter.beginChangeGesture();
    linking = true;
}

void LinkedDrag::mouseUp (const juce::MouseEvent&) { finish(); }

void LinkedDrag::finish()
{
    if (! std::exchange (linking, false))
        return;
    followParameter.endChangeGesture();
}

void LinkedDrag::sliderValueChanged (juce::Slider*)
{
    if (! linking || moving)
        return;
    const juce::ScopedValueSetter<bool> guard (moving, true);
    const double wanted = followStart - ratio * (lead.getValue() - leadStart);
    const double kept = juce::jlimit (follow.getMinimum(), follow.getMaximum(), wanted);
    if (kept != wanted)
        // Follow met an end: lead stops where it did.
        lead.setValue (leadStart - (kept - followStart) / ratio, juce::sendNotificationSync);
    follow.setValue (kept, juce::sendNotificationSync);
}

} // namespace staple
