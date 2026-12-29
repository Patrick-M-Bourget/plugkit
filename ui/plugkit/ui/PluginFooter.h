#pragma once

// New in plugkit: the footer row gate1, delay1, reverb1, limiter1 and the template each built for themselves, the same
// code with different items, lifted here once (Pat, 2026-12-15: nothing copied across repos).

#include "EditorTick.h"
#include "OutputParameters.h"
#include "OutputPopover.h"
#include "OutputReadout.h"
#include "Session.h"
#include "UiScaleMenu.h"
#include "ViewSwitch.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace plugkit::ui
{

// Input comes first when input_gain and input_pan exist. Then the plugin's left items (its FooterSelectors, a readout), left to right; at the far right the UI Scale
// menu, the view icon (ViewSwitch) before it when the plugin has a Compact view, the Output readout,
// draggable as Output Gain, which opens the output popover (OutputPopover) when the plugin has one, and before it the
// plugin's right items, left to right. Tab goes left to right. Both groups share space, shortening readouts
// before tightening selector padding. Named "Footer".
//
// On the editor's tick it reads the plugin (Config::read): the Output readout shows the level the plugin gives
// (outputReadoutText) and reads as not applied while it says so (Global Bypass). A plugin with items of its own to
// update on the tick overrides tickItems, and calls refresh() at the end of its constructor.
class PluginFooter : public juce::Component, private EditorTick::Client
{
public:
    // The editable trim stays stable. Automatic compensation is reported separately in help.
    struct Reading
    {
        double outputDb = 0.0;
        bool notApplied = false;
        bool parallel = false;
        double correctionDb = 0.0;
    };
    struct Config
    {
        juce::String outputGainId;
        std::function<Reading()> read;
        // The Output readout's silent bottom (outputReadoutText).
        double outputSilentDb = outputGainSilentDb;
        // The output popover the Output readout opens; none opens nothing.
        std::optional<OutputPopover::Options> popover;
        // The view icon, between the Output readout and the UI Scale menu.
        bool viewSwitch = true;

        // Standard output section or a standalone gain parameter. The state must outlive the footer.
        // A measured correction is read only when Auto Gain is enabled. Use read for custom estimates.
        static Config standardOutput (juce::AudioProcessorValueTreeState& state, const juce::String& bypassId,
                                      OutputPopover::Options options, std::function<double()> correctionDb = {});
        static Config gainOnly (juce::AudioProcessorValueTreeState& state, const juce::String& gainId, const juce::String& bypassId);
    };

    PluginFooter (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, Session& session, Config config);
    ~PluginFooter() override;

    // Tab visits Input, the left items, then the right items in insertion order, then Output.
    void addLeft (juce::Component& item, std::function<int()> idealWidth);
    void addRight (juce::Component& item, std::function<int()> idealWidth, std::function<int()> compactWidth = {});
    template <typename Item>
    void addLeft (Item& item)
    {
        addLeft (item, [&item] { return item.getIdealWidth(); });
    }
    template <typename Item>
    void addRight (Item& item)
    {
        addRight (item, [&item] { return item.getIdealWidth(); });
    }

    // Reads the plugin now, as the tick does.
    void refresh() { tick (0.0); }

    bool isNarrow() const;
    void resized() override;

    bool hasInput() const { return inputPanel != nullptr; }
    OutputReadout& inputReadout() { return input; }
    InputPopover& inputPopover() { jassert (inputPanel); return *inputPanel; }
    OutputReadout& outputReadout() { return output; }
    // Only with Config::popover.
    OutputPopover& outputPopover()
    {
        jassert (popover != nullptr);
        return *popover;
    }
    UiScaleMenu& uiScaleMenu() { return uiScale; }
    // Available when the session offers Compact and Config::viewSwitch is enabled.
    ViewSwitch& viewSwitch()
    {
        jassert (views != nullptr);
        return *views;
    }

protected:
    // Adaptive plugin controls may collapse within this space. The outer controls stay fixed.
    virtual void layoutItems (juce::Rectangle<int> row);

    // On the tick, after the Output readout: updates the plugin's own items from reading, and returns whether any
    // changed its width (the footer lays itself out again).
    virtual bool tickItems (const Reading&) { return false; }

private:
    struct Item
    {
        juce::Component* component;
        std::function<int()> idealWidth;
        std::function<int()> compactWidth = {};
        bool visible = true;
        int width = 0;
    };

    void tick (double seconds) override;
    void numberTabOrder();

    Config config;
    OutputReadout input { true }, output;
    std::unique_ptr<juce::SliderParameterAttachment> inputGainAttachment;
    std::unique_ptr<InputPopover> inputPanel;
    std::unique_ptr<juce::SliderParameterAttachment> outputGainAttachment;
    std::unique_ptr<OutputPopover> popover;
    std::unique_ptr<ViewSwitch> views;
    UiScaleMenu uiScale;
    std::vector<Item> left, right;
};

} // namespace plugkit::ui
