#include "PluginFooter.h"

#include "staple/Tokens.h"
#include "staple/Help.h"
#include "staple/controls/TextChip.h"

#include <algorithm>

namespace plugkit::ui
{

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
    }
    else
        staple::setHelp (output, "Drag, scroll or use arrows. Shift for fine steps. Double-click or press Home for 0 dB.", "Output");
    if (config.viewSwitch && session.offersCompactView())
        views = std::make_unique<ViewSwitch> (session);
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
    if (const auto text = (reading.parallel ? juce::String ("|| ") : juce::String()) + outputReadoutText (reading.outputDb, config.outputSilentDb); output.getButtonText() != text)
    {
        output.setButtonText (text);
        changed = true;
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
    if (! right.empty())
        row.removeFromRight (footer::gap);
    // The left items in what is left.
    for (auto& item : left)
    {
        item.component->setBounds (row.removeFromLeft (std::min (row.getWidth(), item.idealWidth())));
        row.removeFromLeft (footer::gap);
    }
}

} // namespace plugkit::ui
