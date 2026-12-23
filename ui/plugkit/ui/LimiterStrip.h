#pragma once

// The Gain wheel is the same control in the Full strip and beside the Compact display.
// Both use the display's Ceiling slider for linked gestures.
#include "EditorTick.h"
#include "staple/controls/SlideOutPanel.h"
#include "staple/controls/Tween.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"

#include "plugkit/ui/staple/controls/Wheel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

namespace plugkit::ui
{

class LimiterStrip final : public juce::Component, private plugkit::ui::EditorTick::Client, private juce::Slider::Listener
{
public:
    struct Parameters
    {
        juce::RangedAudioParameter &gain, &ceiling, &lookahead, &attack, &release, &transientLink, &releaseLink,
                                   &inflateEffect, &inflateCurve, &clip, &autoRelease, &truePeak;
        juce::AudioParameterChoice& style;
    };
    LimiterStrip (Parameters parameters, juce::Slider& ceiling);
    ~LimiterStrip() override;

    staple::Wheel& gain() { return gainWheel; }
    void setCompact (bool compact);
    void setMono (bool mono);
    void paint (juce::Graphics&) override;
    staple::IconButton& timingButton() { return timing; }
    bool timingOpen() const { return slide.target() > 0; }
    void setTimingOpen (bool open, bool animate = false);
    bool keyPressed (const juce::KeyPress& key) override;
    void visibilityChanged() override;
    // The knob on the host parameter with this ID (Lookahead, Attack, Release, Transient Link, Inflate Effect, Clip),
    // or nullptr.
    staple::LabelledKnob* knob (const juce::String& parameterId);
    staple::ParameterRing& releaseLinkRing() { return *releaseLinkOnRing; }
    staple::ParameterRing& curveRing() { return *curveOnRing; }
    staple::IconButton& autoReleaseButton() { return autoRelease; }
    staple::LinkedDrag& gainAgainstCeiling() { return *linkedDrag; }
    // Its controls in Tab's order, left to right: each knob with its icon before it and its ring after it.
    std::vector<juce::Component*> tabOrder();

    // How tall it wants to be.
    int idealHeight() const;
    void resized() override;

    static juce::String gainText (double db);

    static constexpr int captionHeight = 14, bottomPad = 8;

private:
    void lookAndFeelChanged() override;
    void tick (double seconds) override;
    void updateTimingHelp();
    void placeTiming();
    void sliderValueChanged (juce::Slider*) override { updateTimingHelp(); }
    staple::LabelledKnob& addKnob (juce::RangedAudioParameter& param, const juce::String& label, float diameter, staple::Icon glyph,
                                   const juce::String& help);

    Parameters params;
    bool compact = false, mono = false;
    juce::String activeProcessing;
    staple::ControlStrip ground;
    staple::Wheel gainWheel;
    staple::IconButton timing { "Timing", staple::Icon::dynamicsOpen };
    std::vector<std::unique_ptr<staple::LabelledKnob>> knobs;
    staple::LabelledKnob *lookaheadKnob = nullptr, *attackKnob = nullptr, *releaseKnob = nullptr, *transientLinkKnob = nullptr,
                         *effectKnob = nullptr, *clipKnob = nullptr;
    std::unique_ptr<staple::ParameterRing> releaseLinkOnRing, curveOnRing;
    staple::IconButton autoRelease { "Auto Release", staple::Icon::automatic };
    std::unique_ptr<juce::ButtonParameterAttachment> autoReleaseAttachment;
    std::unique_ptr<staple::LinkedDrag> linkedDrag;
    std::unique_ptr<staple::SlideOutPanel> timingPanel;
    staple::Tween slide { staple::tokens::motion::dur3Ms, 0.0f };
};

} // namespace plugkit::ui
