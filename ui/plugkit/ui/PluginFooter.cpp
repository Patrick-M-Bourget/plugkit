#include "PluginFooter.h"
#include "FooterSelector.h"
#include "EditorShell.h"

#include "staple/Tokens.h"
#include "staple/Help.h"
#include "staple/controls/TextChip.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace plugkit::ui
{

PluginFooter::Config PluginFooter::Config::standardOutput (juce::AudioProcessorValueTreeState& state, const juce::String& bypassId,
                                                          OutputPopover::Options options, std::function<double()> correctionDb)
{
    Config result;
    result.outputGainId = options.ids.outputGain;
    const auto* bypass = state.getRawParameterValue (bypassId);
    jassert (bypass != nullptr);
    result.read = [reader = OutputParameterReader (state, options.ids), bypass, correction = std::move (correctionDb)] {
        const double adjustment = correction && reader.autoGain() ? correction() : 0.0;
        return Reading { reader.read().gainDb, bypass->load() >= 0.5f, false, adjustment };
    };
    result.popover = std::move (options);
    return result;
}

PluginFooter::Config PluginFooter::Config::gainOnly (juce::AudioProcessorValueTreeState& state, const juce::String& gainId,
                                                    const juce::String& bypassId)
{
    Config result;
    result.outputGainId = gainId;
    result.outputSilentDb = -std::numeric_limits<double>::infinity();
    const auto* gain = state.getRawParameterValue (gainId);
    const auto* bypass = state.getRawParameterValue (bypassId);
    jassert (gain != nullptr && bypass != nullptr);
    result.read = [gain, bypass] { return Reading { gain->load(), bypass->load() >= 0.5f }; };
    return result;
}

PluginFooter::PluginFooter (juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state, Session& session, Config c)
    : EditorTick::Client (static_cast<juce::Component&> (*this)),
      config (std::move (c)),
      uiScale (session)
{
    setName ("Footer");
    staple::TextChip::markFooter (*this);
    output.makeDraggable();
    outputGainAttachment = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter (config.outputGainId), output.outputGain());
    output.outputGain().onValueChange = [this] { tick (0.0); };
    if (config.popover.has_value())
    {
        popover = std::make_unique<OutputPopover> (processor, state, *config.popover);
        popover->attachTo (output, *this);
        // Keep the action available to assistive technology even with the
        // strip collapsed. The description carries live compensation instead.
        const juce::String action = popover->mixKnob() ? "Click or press Return for Mix and output controls."
                                                     : "Click or press Return for output controls.";
        output.setHelpText (action + " Drag to trim. Shift for fine steps. Double-click or Home resets trim.");
        auto* gain = state.getParameter ("input_gain");
        if (gain && state.getParameter ("input_pan"))
        {
            input.showDirection();
            output.showDirection();
            input.makeDraggable();
            inputGainAttachment = std::make_unique<juce::SliderParameterAttachment> (*gain, input.setting());
            inputPanel = std::make_unique<InputPopover> (processor, state);
            inputPanel->attachTo (input, *this);
            input.setting().onValueChange = [this] { tick (0.0); };
            addAndMakeVisible (input);
            input.onClick = [this, open = input.onClick] { if (popover->isOpen()) popover->close(); open(); };
            output.onClick = [this, open = output.onClick] { if (inputPanel->isOpen()) inputPanel->close(); open(); };
        }
    }
    else
        staple::setHelp (output, "Drag, scroll or use arrows. Shift for fine steps. Double-click or press Home for 0 dB.", "Output");
    // Resolve the containing shell at pick time. A standalone footer can still
    // exercise the session without a window, and custom editors can override either callback.
    const auto resizeEditor = [this] {
        if (auto* shell = findParentComponentOfClass<EditorShell>())
            shell->applyUiScale();
    };
    uiScale.onPicked = [resizeEditor] (int) { resizeEditor(); };
    if (config.viewSwitch && session.offersCompactView())
    {
        views = std::make_unique<ViewSwitch> (session);
        views->onPicked = resizeEditor;
    }
    for (juce::Component* child : { static_cast<juce::Component*> (&output), static_cast<juce::Component*> (&uiScale) })
        addAndMakeVisible (*child);
    if (views != nullptr)
        addAndMakeVisible (*views);
    numberTabOrder();
    tick (0.0);
}

PluginFooter::~PluginFooter() = default;

void PluginFooter::addLeft (juce::Component& item, std::function<int()> idealWidth)
{
    left.push_back ({ &item, std::move (idealWidth) });
    addAndMakeVisible (item);
    numberTabOrder();
}

void PluginFooter::addRight (juce::Component& item, std::function<int()> idealWidth, std::function<int()> compactWidth)
{
    right.push_back ({ &item, std::move (idealWidth), std::move (compactWidth) });
    addAndMakeVisible (item);
    numberTabOrder();
}

void PluginFooter::numberTabOrder()
{
    int order = 0;
    if (inputPanel) input.setExplicitFocusOrder (++order);
    for (auto& item : left)
        item.component->setExplicitFocusOrder (++order);
    for (auto& item : right)
        item.component->setExplicitFocusOrder (++order);
    output.setExplicitFocusOrder (++order);
    if (views != nullptr)
        views->setExplicitFocusOrder (++order);
    uiScale.setExplicitFocusOrder (++order);
}

void PluginFooter::tick (double)
{
    const auto reading = config.read != nullptr ? config.read() : Reading {};
    bool changed = false;
    if (inputPanel)
    {
        const auto text = outputReadoutText (input.setting().getValue());
        if (input.getButtonText() != text)
        {
            input.setButtonText (text);
            changed = true;
        }
        input.setNotApplied (reading.notApplied);
    }
    if (const auto text = (reading.parallel ? juce::String ("|| ") : juce::String()) + outputReadoutText (reading.outputDb, config.outputSilentDb); output.getButtonText() != text)
    {
        output.setButtonText (text);
        changed = true;
    }
    if (popover)
    {
        juce::StringArray details;
        if (auto* monitor = popover->monitorToggle())
        {
            output.setMonitorActive (monitor->getToggleState());
            details.add (monitor->getTitle() + (output.monitorActive() ? " monitoring on. Open Out to switch it off" : " available in Out"));
        }
        if (reading.parallel)
            details.add ("Parallel compression on: Dry is mixed in");
        if (! reading.notApplied && std::isfinite (reading.correctionDb) && std::abs (reading.correctionDb) >= 0.05)
            details.add ("Auto Gain: " + outputReadoutText (reading.correctionDb));
        const auto description = details.joinIntoString (". ");
        if (description != output.getDescription())
            output.setDescription (description);
        const auto help = (description.isEmpty() ? juce::String() : description + ". ") + output.getHelpText();
        if (staple::helpTextOf (output) != help)
            staple::setHelp (output, help, "Output");
    }
    changed = tickItems (reading) || changed;
    // Attachments may reveal a mode-specific choice (e.g. Ping-Pong Start)
    // without changing the output text or resizing the editor.
    for (const auto* group : { &left, &right })
        for (const auto& item : *group)
            if (item.visible != item.component->isVisible()) changed = true;
    if (changed)
        resized();
    output.setNotApplied (reading.notApplied);
}

bool PluginFooter::isNarrow() const
{
    // Below 784 logical pixels the four-choice Compact row needs smaller insets.
    return getWidth() < 784;
}

void PluginFooter::resized()
{
    namespace footer = staple::tokens::footer;
    // Compress whitespace at small logical sizes. Both trims retain full precision.
    const bool narrow = isNarrow();
    const float inset = narrow ? 2.0f : 6.0f;
    input.setPadding (inset, inset);
    output.setPadding (inset + (output.hasMonitorSlot() ? 14.0f : 0.0f), inset);
    const int edgeGap = narrow ? 4 : footer::gap;
    auto row = getLocalBounds().reduced (narrow ? 4 : footer::inset, 0);
    row = row.withSizeKeepingCentre (row.getWidth(), footer::itemHeight);
    // From the right: the UI Scale menu, the view switch, the Output readout, then the right items.
    uiScale.setBounds (row.removeFromRight (footer::itemHeight));
    row.removeFromRight (edgeGap);
    if (views != nullptr)
    {
        views->setBounds (row.removeFromRight (views->idealWidth()));
        row.removeFromRight (edgeGap);
    }
    output.setBounds (row.removeFromRight (output.preferredWidth()));
    if (inputPanel)
    {
        input.setBounds (row.removeFromLeft (input.preferredWidth()));
        row.removeFromLeft (edgeGap);
    }
    layoutItems (row);
}

void PluginFooter::layoutItems (juce::Rectangle<int> row)
{
    namespace footer = staple::tokens::footer;
    // Reserve the standard anchors first. Measure both groups against the same budget
    // so a right-hand selector cannot displace Key or squeeze the leftmost value.
    const int available = row.getWidth();
    constexpr int minimumGap = 4;
    int count = 0, selectors = 0, total = 0;
    for (auto* group : { &left, &right })
        for (auto& item : *group)
        {
            item.visible = item.component->isVisible();
            if (! item.visible) continue;
            ++count;
            if (auto* selector = dynamic_cast<FooterSelector*> (item.component))
            {
                ++selectors;
                selector->setFooterPadding (0);
            }
            else if (auto* readout = dynamic_cast<FooterReadout*> (item.component))
            {
                const float inset = isNarrow() ? 2.0f : 6.0f;
                readout->setPadding (inset, inset);
            }
            item.width = item.idealWidth();
            total += item.width;
        }
    if (count == 0) return;

    // Spend whitespace before shortening a value. Measure again after padding
    // changes because selectors clamp their insets to keep glyphs legible.
    const int deficit = total + count * minimumGap - available;
    if (deficit > 0 && selectors > 0)
    {
        const int trim = (deficit + selectors - 1) / selectors;
        for (auto* group : { &left, &right })
            for (auto& item : *group)
                if (item.visible)
                    if (auto* selector = dynamic_cast<FooterSelector*> (item.component))
                    {
                        selector->setFooterPadding (trim);
                        const int width = item.idealWidth();
                        total += width - item.width;
                        item.width = width;
                    }
    }

    // Only the owner knows how to abbreviate a setting without losing its
    // state. A readout's label alone cannot stand in for a numeric value.
    for (auto* group : { &left, &right })
        for (auto& item : *group)
            if (item.visible && item.compactWidth && total + count * minimumGap > available)
            {
                const int width = std::min (item.width, item.compactWidth());
                total -= item.width - width;
                item.width = width;
            }

    const int gap = std::clamp ((available - total) / count, minimumGap, footer::gap);
    for (auto item = right.rbegin(); item != right.rend(); ++item)
        if (item->visible)
        {
            row.removeFromRight (gap);
            item->component->setBounds (row.removeFromRight (item->width));
        }
    for (const auto& item : left)
        if (item.visible)
        {
            item.component->setBounds (row.removeFromLeft (item.width));
            row.removeFromLeft (gap);
        }
}

} // namespace plugkit::ui
