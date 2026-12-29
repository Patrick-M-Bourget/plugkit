#pragma once

// The Gain wheel is the same control in the Full strip and beside the Compact display.
// Both use the display's Ceiling slider for linked gestures.
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"

#include "plugkit/ui/staple/controls/Wheel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace plugkit::ui
{

class LimiterStrip final : public juce::Component, private juce::Slider::Listener
{
public:
    struct Parameters
    {
        juce::RangedAudioParameter &gain, &ceiling, &attack, &release, &transientLink, &releaseLink,
                                   &inflateEffect, &inflateCurve, &clip, &autoRelease;
        juce::AudioParameterChoice& style;
    };
    LimiterStrip (Parameters parameters, juce::Slider& ceiling);
    ~LimiterStrip() override;

    staple::Wheel& gain() { return gainWheel; }
    void setCompact (bool compact);
    void setMono (bool mono);
    void paint (juce::Graphics&) override;
    // Standalone dials only. Clip is gain().satellite(), Lookahead lives in Quality.
    staple::LabelledKnob* knob (const juce::String& parameterId);
    staple::ParameterRing& releaseLinkRing() { return releaseLinkOnRing; }
    staple::ParameterRing& curveRing() { return curveOnRing; }
    staple::IconButton& autoReleaseButton() { return autoRelease; }
    staple::LinkedDrag& gainAgainstCeiling() { return linkedDrag; }
    // Its controls in Tab's order, left to right: each knob followed by its secondary controls.
    std::vector<juce::Component*> tabOrder();

    // How tall it wants to be.
    int idealHeight() const;
    void resized() override;

    static juce::String gainText (double db);

    static constexpr int captionHeight = 14, bottomPad = 8;

private:
    void lookAndFeelChanged() override;
    void sliderValueChanged (juce::Slider*) override { updateInflateStatus(); }
    void updateInflateStatus();
    void updateReleaseHelp();

    Parameters params;
    bool compact = false, mono = false;
    juce::String activeProcessing;
    staple::ControlStrip ground;
    staple::Wheel gainWheel;
    staple::LabelledKnob transientLink, attack, release, inflate;
    staple::ParameterRing releaseLinkOnRing, curveOnRing;
    staple::IconButton autoRelease { "Auto Release", staple::Icon::automatic };
    juce::ButtonParameterAttachment autoReleaseAttachment;
    staple::LinkedDrag linkedDrag;
};

} // namespace plugkit::ui
