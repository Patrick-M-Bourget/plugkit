#pragma once

// New in plugkit, lifted from eq1's plugin/OutputPopover.h (eq1 at 9f171ae): its OutputPopover and outputPanText,
// attached to the Output section's host parameters by ID (OutputParameterIds) where eq1's reads its own processor's,
// with its Output Meter toggle given by the plugin, or left out, and its Auto Gain tooltip the plugin's to set (eq1's
// names EQ changes). Its look, sizes, tooltips and behaviour are eq1's. Listed in eq1#231.

#include "FooterPopoverFrame.h"
#include "OutputParameters.h"
#include "PopoverSlider.h"
#include "staple/controls/Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{

// What the Output Pan slider reads beneath it: "Centre", else how far towards which side of its Pan Mode, in whole
// percent ("40 L", "20 S").
juce::String outputPanText (double pan, bool midSide);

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
};

// The output popover the footer's Output readout opens (eq1's HANDOFF.md §5.7): the Output Gain knob with the Pan Mode
// chip at its bottom right, the Output Pan slider with its readout, then Phase Invert, Auto Gain (for a plugin with it)
// and, for a plugin
// whose Output Meter can be hidden, the Output Meter's toggle, sharing the row. Every control but the Output Meter's is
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
    // What the Output Pan slider reads now.
    juce::String panReadout() const;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    // Follows the processor: the track between mono and stereo, and whether the Output Meter is shown, which a
    // restored session changes too.
    void followProcessor() override;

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

    std::unique_ptr<SliderAttachment> outputGainAttachment, outputPanAttachment;
    std::unique_ptr<ButtonAttachment> panModeAttachment, phaseInvertAttachment, autoGainAttachment;
};

} // namespace plugkit::ui
