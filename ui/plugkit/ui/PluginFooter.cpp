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

void PluginFooter::addRight (juce::Component& item, std::function<int()> idealWidth)
{
    right.push_back ({ &item, std::move (idealWidth) });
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
        if (reading.parallel)
            details.add ("Parallel compression on: Dry is mixed in");
        if (! reading.notApplied && std::isfinite (reading.correctionDb) && std::abs (reading.correctionDb) >= 0.05)
            details.add ("Auto Gain: " + outputReadoutText (reading.correctionDb));
        const auto description = details.joinIntoString (". ");
        if (description != output.getDescription())
            output.setDescription (description);
        const auto help = (description.isEmpty() ? juce::String() : description + ". ")
                        + "Click for output controls. Drag to trim. Shift for fine steps. Double-click or Home resets trim.";
        if (staple::helpTextOf (output) != help)
            staple::setHelp (output, help, "Output");
    }
    changed = tickItems (reading) || changed;
    if (changed)
        resized();
    output.setNotApplied (reading.notApplied);
}

void PluginFooter::resized()
{
    namespace footer = staple::tokens::footer;
    auto row = getLocalBounds().reduced (footer::inset, 0);
    row = row.withSizeKeepingCentre (row.getWidth(), footer::itemHeight);
    // From the right: the UI Scale menu, the view switch, the Output readout, then the right items.
    uiScale.setBounds (row.removeFromRight (footer::itemHeight));
    row.removeFromRight (footer::gap);
    if (views != nullptr)
    {
        views->setBounds (row.removeFromRight (views->idealWidth()));
        row.removeFromRight (footer::gap);
    }
    output.setBounds (row.removeFromRight (output.preferredWidth()));
    if (inputPanel)
    {
        input.setBounds (row.removeFromLeft (input.preferredWidth()));
        row.removeFromLeft (footer::gap);
    }
    layoutItems (row);
}

void PluginFooter::layoutItems (juce::Rectangle<int> row)
{
    namespace footer = staple::tokens::footer;
    for (auto item = right.rbegin(); item != right.rend(); ++item)
    {
        row.removeFromRight (footer::gap);
        item->component->setBounds (row.removeFromRight (item->idealWidth()));
    }
    // Measure full labels on every resize so expanding the window restores the
    // standard inset. Only tighten selectors if shortening readouts cannot fit.
    int spare = row.getWidth(), recoverable = 0, selectors = 0;
    for (const auto& item : left)
    {
        if (auto* selector = dynamic_cast<FooterSelector*> (item.component))
        {
            selector->chip().setPadding (footer::selectorPaddingLeft, footer::selectorPaddingRight);
            ++selectors;
        }
        const int width = item.idealWidth();
        spare -= width + footer::gap;
        if (auto* readout = dynamic_cast<FooterReadout*> (item.component))
            recoverable += std::max (0, width - readout->getShrunkWidth());
    }
    if (selectors && spare + recoverable < 0)
    {
        const int needed = (-spare - recoverable + selectors - 1) / selectors;
        const float inset = std::max (4.0f, (footer::selectorPaddingLeft + footer::selectorPaddingRight - needed) * 0.5f);
        for (const auto& item : left)
            if (auto* selector = dynamic_cast<FooterSelector*> (item.component))
            {
                const int before = item.idealWidth();
                selector->chip().setPadding (inset, inset);
                spare += before - item.idealWidth();
            }
    }
    row.removeFromRight (footer::gap);
    for (auto& item : left)
    {
        int width = item.idealWidth();
        if (spare < 0)
            if (auto* readout = dynamic_cast<FooterReadout*> (item.component))
            {
                const int saved = std::max (0, width - readout->getShrunkWidth());
                width -= saved;
                spare += saved;
            }
        item.component->setBounds (row.removeFromLeft (std::min (row.getWidth(), width)));
        row.removeFromLeft (footer::gap);
    }
}

} // namespace plugkit::ui
