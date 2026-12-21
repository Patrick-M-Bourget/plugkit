#pragma once

// Shared limiter controls. The Level display owns Ceiling in Full. Compact
// offers the same parameter as a drag readout beside the control row.
#include "FooterReadout.h"
#include "staple/controls/SectionTab.h"
#include "staple/controls/Popover.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/staple/controls/ControlStrip.h"
#include "plugkit/ui/staple/controls/IconButton.h"
#include "plugkit/ui/staple/controls/LabelledKnob.h"
#include "plugkit/ui/staple/controls/LinkedDrag.h"
#include "plugkit/ui/staple/controls/ParameterRing.h"

#include "plugkit/ui/staple/controls/Wheel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>
#include <vector>

namespace plugkit::ui
{

class LimiterStrip final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    // Which view's strip: its knob sizes (the refined tiers) and where each control's centre sits across its width.
    enum class Variant
    {
        full,
        compact
    };

    struct Parameters
    {
        juce::RangedAudioParameter &gain, &ceiling, &lookahead, &attack, &release, &transientLink, &releaseLink,
                                   &inflateEffect, &inflateCurve, &clip, &autoRelease, &truePeak;
        juce::AudioParameterChoice& style;
    };
    LimiterStrip (Parameters parameters, Variant variant);
    ~LimiterStrip() override;

    staple::Wheel& gain() { return gainWheel; }
    FooterReadout& ceiling() { return ceilingValue; }
    staple::SectionTab& timingTab() { return timing; }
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


    // Gain's reading in its face, and the Ceiling's ("−1.0 dBTP" while True Peak is on, else dBFS).
    static juce::String gainText (double db);
    static juce::String ceilingText (double db, bool truePeakOn);

    static constexpr int captionHeight = 14, bottomPad = 8;

private:
    void lookAndFeelChanged() override;
    void tick (double seconds) override;
    staple::LabelledKnob& addKnob (juce::RangedAudioParameter& param, const juce::String& label, float diameter, staple::Icon glyph,
                                   const juce::String& help);

    Parameters params;
    const Variant variant;
    staple::ControlStrip ground;
    staple::Wheel gainWheel;
    FooterReadout ceilingValue { "Ceiling", "Ceiling", "Drag to set the peak limit" };
    std::unique_ptr<juce::SliderParameterAttachment> ceilingAttachment;
    staple::SectionTab timing { "Timing" };
    staple::Popover timingPanel;
    std::vector<std::unique_ptr<staple::LabelledKnob>> knobs;
    staple::LabelledKnob *lookaheadKnob = nullptr, *attackKnob = nullptr, *releaseKnob = nullptr, *transientLinkKnob = nullptr,
                         *effectKnob = nullptr, *clipKnob = nullptr;
    std::unique_ptr<staple::ParameterRing> releaseLinkOnRing, curveOnRing;
    staple::IconButton autoRelease { "Auto Release", staple::Icon::automatic };
    std::unique_ptr<juce::ButtonParameterAttachment> autoReleaseAttachment;
    std::unique_ptr<staple::LinkedDrag> linkedDrag;

};

} // namespace plugkit::ui
