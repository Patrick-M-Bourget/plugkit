// New in plugkit for a knob's power toggle in its face (plugkit#369).

#include "PowerToggle.h"

namespace staple
{

PowerToggleAttachment::PowerToggleAttachment (Knob& k, juce::RangedAudioParameter& p)
    : knob (k), parameter (p), attachment (p, [this] (float value) {
          on = value >= 0.5f;
          knob.repaint();
      })
{
    knob.setPowerToggle ([this] { return on; }, [this] (bool now) { attachment.setValueAsCompleteGesture (now ? 1.0f : 0.0f); });
    attachment.sendInitialUpdate();
}

PowerToggleAttachment::~PowerToggleAttachment()
{
    knob.setPowerToggle ({}, {});
}

} // namespace staple
