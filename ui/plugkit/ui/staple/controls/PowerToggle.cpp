// New in plugkit for a knob's power toggle in its face (plugkit#369).

#include "PowerToggle.h"

namespace staple
{

PowerToggleAttachment::PowerToggleAttachment (Knob& k, juce::RangedAudioParameter& p)
    : knob (k), parameter (p), attachment (p, [this] (float value) {
          on = value >= 0.5f;
          if (! on)
              for (const auto& slider : sliders)
                  if (slider) slider->cancelUserEdit();
          knob.repaint();
          if (knob.isShowing())
              if (auto* handler = knob.getAccessibilityHandler())
                  handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
      })
{
    knob.setPowerToggle ([this] { return on; },
                         [this] (bool now) { attachment.setValueAsCompleteGesture (now ? 1.0f : 0.0f); },
                         parameter.getName (64));
    attachment.sendInitialUpdate();
}

PowerToggleAttachment::~PowerToggleAttachment()
{
    for (const auto& slider : sliders)
        if (slider) slider->activateOnChange = {};
    knob.setPowerToggle ({}, {});
}

void PowerToggleAttachment::activateOnEdit (plugkit::ui::KeyboardSlider& slider)
{
    jassert (! slider.activateOnChange);
    sliders.emplace_back (&slider);
    slider.activateOnChange = [this] {
        if (parameter.getValue() < 0.5f)
            attachment.setValueAsCompleteGesture (1.0f);
    };
}

} // namespace staple
