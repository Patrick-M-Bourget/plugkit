#pragma once

// New in plugkit, lifted from eq1's plugin/OutputPopover.h (eq1 at 9f171ae): its OutputPopover and outputPanText,
// attached to the Output section's host parameters by ID (OutputParameterIds) where eq1's reads its own processor's,
// with its Output Meter toggle given by the plugin, or left out, and its Auto Gain tooltip the plugin's to set (eq1's
// names EQ changes). Its look, sizes, tooltips and behaviour are eq1's. Listed in eq1#231.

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
    // A Ceiling knob (dB) beside Output Gain, both then named under them ("Output Gain", "Ceiling") as a small knob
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

// The input's level and pan, Pro-R 2's Input, for a plugin with an Input stage (plugkit's InputStage.h, reverb1's
// first): an Input Gain knob left of Output Gain, with Input Pan as a bipolar ring on it, both named under them, the
// card then wider. Each is attached to the plugin's own host parameter by ID (Input Gain in dB, Input Pan in percent,
// as InputStage's ranges); empty IDs leave it out, so by default the popover is as it was.
struct OutputPopoverInput
{
    juce::String gain, pan;
    juce::String gainTooltip = "Input Gain: the level into the plugin, before anything else. Double-click for 0 dB";

    bool has() const { return gain.isNotEmpty() && pan.isNotEmpty(); }
};

// What a plugin chooses for its output popover (OutputPopover).
struct OutputPopoverOptions
{
    // With ids.autoGain empty (OutputParameterIds::withoutAutoGain()) the popover has no Auto Gain toggle.
    OutputParameterIds ids;
    // The Output Meter's toggle: whether the meter is shown, and showing or hiding it, which isn't a host parameter
    // or an undo step; the plugin keeps it with its session. Without both, the popover has no such toggle.
    std::function<bool()> isMeterShown;
    std::function<void (bool shown)> setMeterShown;
    // What Auto Gain's toggle says it does: eq1's reads "so EQ changes are heard without a loudness bias".
    juce::String autoGainTooltip = "Auto Gain: compensates the output level so changes are heard without a loudness bias";
    // The optional pieces the plugin's output has (OutputExtras); none by default.
    OutputExtras extras;
    // Output Pan as a bipolar ring on the Output Gain knob (staple::ParameterRing, filled from 12 o'clock), as FabFilter's
    // output knobs carry theirs, in place of the Pan slider under it: the card is then that slider's row shorter. The
    // ring's Readout reads outputPanText. Off by default, until each plugin opts in.
    bool panRing = false;
    // Input Gain and Input Pan, left of Output Gain (OutputPopoverInput); none by default.
    OutputPopoverInput input;
};

// The output popover the footer's Output readout opens (eq1's HANDOFF.md §5.7): the Output Gain knob with the Pan Mode
// chip at its bottom right, the Output Pan slider with its readout, then Phase Invert, Auto Gain (for a plugin with it)
// and, for a plugin
// whose Output Meter can be hidden, the Output Meter's toggle, sharing the row. A plugin whose output has them adds the
// optional pieces (OutputExtras): an Input Gain knob with Input Pan on its ring before Output Gain (Options::input), a
// Ceiling knob beside Output Gain, the two named under them, the card then wider;
// Dry and Wet sliders under Output Pan; and the Limiter's "L" after Auto Gain in the toggle row. Tab's order is the
// reading order: Output Gain, Ceiling, Pan Mode, Output Pan, Dry, Wet, then the toggles. Every control but the Output Meter's is
// attached to its host parameter (addOutputParameters); Pan Mode and Output Pan are dimmed and disabled while the
// processor's main output is mono, where they have no effect. While open it follows the processor on the editor's
// tick; it shows the processor's state again as it opens (FooterPopoverFrame). The footer wires it to its Output
// readout with attachTo.
class OutputPopover final : public FooterPopoverFrame
{
public:
    using Options = OutputPopoverOptions;

    // Attached to the Output section's parameters in state, which processor holds.
    OutputPopover (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, Options options = {});
    ~OutputPopover() override;

    // After the Output Meter's toggle shows or hides it.
    std::function<void()> onMeterToggled;

    bool hasMeterToggle() const { return showMeter != nullptr; }
    bool hasAutoGainToggle() const { return options.ids.hasAutoGain(); }
    // The optional pieces, where the plugin has them (OutputExtras).
    staple::Knob* ceilingKnob() { return ceiling.get(); }
    PopoverSlider* drySlider() { return dry.get(); }
    PopoverSlider* wetSlider() { return wet.get(); }
    OutputToggle* limiterToggle() { return limiter.get(); }
    // Ceiling's ring, where the plugin gives its limiter's Gain Reduction.
    staple::LevelRing* ceilingRing() { return ring.get(); }
    // Output Pan's ring on Output Gain, where the plugin asks for it (Options::panRing); else Output Pan is the slider.
    staple::ParameterRing* outputPanRing() { return panRing.get(); }
    // Input Gain and its Input Pan ring, where the plugin asks for them (Options::input).
    staple::Knob* inputGainKnob() { return inputGain.get(); }
    staple::ParameterRing* inputPanRing() { return inputPan.get(); }
    // What the Output Pan slider reads now.
    juce::String panReadout() const;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // Follows the processor: the track between mono and stereo, and whether the Output Meter is shown, which a
    // restored session changes too.
    void followProcessor() override;
    // How many knobs share the top row: Output Gain, with Input before it and Ceiling after it where the plugin has them.
    int knobCount() const { return 1 + (inputGain != nullptr ? 1 : 0) + (ceiling != nullptr ? 1 : 0); }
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
    std::unique_ptr<OutputToggle> showMeter;
    // The optional pieces (OutputExtras).
    std::unique_ptr<staple::Knob> ceiling;
    std::unique_ptr<staple::LevelRing> ring;
    std::unique_ptr<staple::ParameterRing> panRing;
    std::unique_ptr<staple::Knob> inputGain;
    std::unique_ptr<staple::ParameterRing> inputPan;
    // The line between the sliders (or the knobs, with no slider) and the toggles, laid out in resized().
    juce::Rectangle<int> divider;
    std::unique_ptr<PopoverSlider> dry, wet;
    std::unique_ptr<OutputToggle> limiter;

    std::unique_ptr<SliderAttachment> inputGainAttachment, outputGainAttachment, outputPanAttachment, ceilingAttachment, dryAttachment, wetAttachment;
    std::unique_ptr<ButtonAttachment> panModeAttachment, phaseInvertAttachment, autoGainAttachment, limiterAttachment;
};

} // namespace plugkit::ui
