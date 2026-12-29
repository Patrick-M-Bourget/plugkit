#pragma once

#include "plugkit/ui/FooterPopoverFrame.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/PopoverSlider.h"
#include "plugkit/ui/staple/controls/PillButton.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

namespace plugkit::ui
{

// The Quality popover the footer's Quality readout opens (plugkit-ui's FooterPopoverFrame, as eq1's output popover
// opens from its readout): the set-once options of the limiter's quality and finish, top to bottom, which is Tab's
// order too. True Peak and DC Filter sit above Oversampling and Dither. The Dither dropdown
// sets Noise Shaping with it ("16 bit (Light)") as one undo step. Each writes its host
// parameter, so it follows an undo, a Preset and a restored session.
class QualityPopover final : public plugkit::ui::FooterPopoverFrame
{
public:
    // Choice indices follow Off/16/24 and Flat/Light/Strong. The editor owns these parameters.
    struct Parameters
    {
        juce::RangedAudioParameter& peak;
        juce::RangedAudioParameter& oversampling;
        juce::RangedAudioParameter& depth;
        juce::RangedAudioParameter& shaping;
        juce::RangedAudioParameter& dc;
        juce::RangedAudioParameter* lookahead = nullptr;
        std::function<double()> sampleRate = {};
    };
    QualityPopover (Parameters parameters, EditHistory& history);
    ~QualityPopover() override;

    staple::PillButton& truePeakButton() { return truePeak; }
    plugkit::ui::FooterSelector& oversamplingSelector() { return oversampling; }
    plugkit::ui::FooterSelector& ditherSelector() { return dither; }
    staple::PillButton& dcFilterButton() { return dcFilter; }

    PopoverSlider& lookaheadSlider() { return lookahead; }

    juce::String summary() const;
    FooterReadout& readout() { return trigger; }
    const juce::String& latencyText() const { return latency; }
    void paint (juce::Graphics& g) override;
    void resized() override;

    // The Dither dropdown's choices: Off, then 16 bit and 24 bit each with Flat, Light and Strong Noise Shaping, as one
    // code each, read as "16 bit (Light)".
    static int ditherCode (int depth, int shaping);
    static juce::String ditherText (int code);

    static constexpr int padding = 14, rowGap = 10;

private:
    void followProcessor() override;
    void updateReadout();

    FooterReadout trigger { "Quality", "Quality", "Set Lookahead, True Peak, oversampling, dither and DC filtering. Check latency here." };

    Parameters parameters;
    juce::String latency;
    static constexpr int latencyHeight = 18;

    staple::PillButton truePeak { "True Peak" };
    std::unique_ptr<juce::ButtonParameterAttachment> truePeakAttachment;
    plugkit::ui::FooterSelector oversampling, dither;
    staple::PillButton dcFilter { "DC Filter" };
    std::unique_ptr<juce::ButtonParameterAttachment> dcFilterAttachment;
    PopoverSlider lookahead { PopoverSlider::Fill::fromLeft, "Lookahead" };
    std::unique_ptr<juce::SliderParameterAttachment> lookaheadAttachment;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> readings;
};

// Show the peak mode, oversampling and active dither depth. DC stays in the popover.
juce::String qualityText (const QualityPopover::Parameters& settings);

} // namespace plugkit::ui
