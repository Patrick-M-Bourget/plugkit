#pragma once

#include "FooterPopoverFrame.h"
#include "OutputParameters.h"
#include "PopoverSlider.h"
#include "staple/controls/Knob.h"
#include "staple/controls/LevelRing.h"
#include "staple/controls/ParameterRing.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{

// What the Output Pan slider reads beneath it: "Centre", else how far towards which side of its Pan Mode, in whole
// percent ("40 L", "20 S").
juce::String outputPanText (double pan, bool midSide);

// The output section's optional pieces, for a plugin whose output has them (comp1's first): a Ceiling knob, Dry and Wet
// levels and an output limiter's switch. Each is attached to the plugin's own host parameter by ID: the parameters and
// what they do are the plugin's (addOutputParameters adds none of them). An empty ID leaves its piece out, so with
// none the popover is eq1's own. limiter1, whose Ceiling is a main control, leaves these out.
struct OutputExtras
{
    // A Ceiling knob (dB) beside Output Gain, both then named under them ("Output", "Ceiling") as a small knob
    // is (staple::paintKnobName).
    juce::String ceiling;
    // With a Ceiling: the limiter's Gain Reduction to show in Ceiling's ring, filled down from the top of its range in
    // dynRange as a Gain Reduction meter hangs (staple::LevelRing), the level to show seconds after the last tick. Left
    // empty, Ceiling has no ring.
    staple::LevelRing::Level limiterGainReduction;
    // Dry and Wet, the levels the plugin's unprocessed and processed paths are summed at (dB, Off at the bottom):
    // level sliders under Output Pan, each reading its name at the left and its level at the right ("Off", "-6.0 dB").
    juce::String dry, wet;
    juce::String dryTooltip = "Dry: the unprocessed signal's level, summed with Wet for parallel processing. Double-click for Off";
    juce::String wetTooltip = "Wet: the processed signal's level. Double-click for 0 dB";
    // The output limiter's switch, "L", in the toggle row after Auto Gain.
    juce::String limiter;
    juce::String limiterTooltip = "Limiter: keeps the output from passing the Ceiling";

    bool hasCeiling() const { return ceiling.isNotEmpty(); }
    bool hasDryWet() const { return dry.isNotEmpty() && wet.isNotEmpty(); }
    bool hasLimiter() const { return limiter.isNotEmpty(); }
};

// The same gain face and bipolar ring as Output, anchored to the left readout.
class InputPopover final : public FooterPopoverFrame
{
public:
    InputPopover (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&);
    staple::Knob* inputGainKnob() { return &gain; }
    staple::ParameterRing* inputPanRing() { return &pan; }
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void followProcessor() override;
    juce::AudioProcessor& processor;
    staple::Knob gain;
    staple::ParameterRing pan;
    juce::SliderParameterAttachment attachment;
};

// What a plugin chooses for its output popover (OutputPopover).
struct OutputPopoverOptions
{
    // With ids.autoGain empty (OutputParameterIds::withoutAutoGain()) the popover has no Auto Gain toggle.
    OutputParameterIds ids;
    // What Auto Gain's toggle says it does: eq1's reads "so EQ changes are heard without a loudness bias".
    juce::String autoGainTooltip = "Auto Gain: compensates the output level so changes are heard without a loudness bias";
    // The optional pieces the plugin's output has (OutputExtras); none by default.
    OutputExtras extras;
    // Output Pan lives on the gain knob's outer ring. Set false for the separate slider.
    bool panRing = true;
    // Hide retired Comp1 controls unless the current patch uses them.
    bool legacyExtras = false;
};

class OutputPopover final : public FooterPopoverFrame
{
public:
    using Options = OutputPopoverOptions;

    // Attached to the Output section's parameters in state, which processor holds.
    OutputPopover (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, Options options = {});
    ~OutputPopover() override;

    // A processor-owned listening mode can occupy the Auto Gain slot without a parameter attachment.
    void setMonitorToggle (OutputToggle&);
    OutputToggle* monitorToggle() const { return monitor.getComponent(); }
    bool hasAutoGainToggle() const { return options.ids.hasAutoGain(); }
    // The optional pieces, where the plugin has them (OutputExtras).
    staple::Knob* ceilingKnob() { return ceiling.get(); }
    PopoverSlider* drySlider() { return dry.get(); }
    PopoverSlider* wetSlider() { return wet.get(); }
    OutputToggle* limiterToggle() { return limiter.get(); }
    // Ceiling's ring, where the plugin gives its limiter's Gain Reduction.
    staple::LevelRing* ceilingRing() { return ring.get(); }
    // Null only when an editor explicitly requests the separate Pan slider.
    staple::ParameterRing* outputPanRing() { return panRing.get(); }
    staple::Knob* mixKnob() { return mix.get(); }
    // What the Output Pan slider reads now.
    juce::String panReadout() const;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void followProcessor() override;
    void sizeForControls();
    int knobCount() const { return 1 + (mix ? 1 : 0) + (showCeiling ? 1 : 0); }
    bool showCeiling = false, showLevels = false, showLimiter = false;
    // Where a knob's name goes, under its face, with more than one knob in the row.
    juce::Rectangle<int> nameArea (const staple::Knob& knob) const;
    static constexpr int knobColumn = 88;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    class PanModeChip;

    juce::AudioProcessor& processor;
    Options options;
    staple::Knob outputGain;
    std::unique_ptr<PanModeChip> panMode;
    PopoverSlider outputPan { PopoverSlider::Fill::fromCentre, "Output Pan" };
    OutputToggle phaseInvert, autoGain;
    juce::Component::SafePointer<OutputToggle> monitor;

    // The optional pieces (OutputExtras).
    std::unique_ptr<staple::Knob> ceiling;
    std::unique_ptr<staple::LevelRing> ring;
    std::unique_ptr<staple::ParameterRing> panRing;
    std::unique_ptr<staple::Knob> mix;
    // The line between the sliders (or the knobs, with no slider) and the toggles, laid out in resized().
    juce::Rectangle<int> divider;
    std::unique_ptr<PopoverSlider> dry, wet;
    std::unique_ptr<OutputToggle> limiter;

    std::unique_ptr<SliderAttachment> mixAttachment, outputGainAttachment, outputPanAttachment, ceilingAttachment, dryAttachment, wetAttachment;
    std::unique_ptr<ButtonAttachment> panModeAttachment, phaseInvertAttachment, autoGainAttachment, limiterAttachment;
};

} // namespace plugkit::ui
