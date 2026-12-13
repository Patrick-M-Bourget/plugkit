#include "PluginEditor.h"

#include "Parameters.h"

#include <algorithm>

namespace @NAME@
{

Footer::Footer (PluginProcessor& p)
    : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      processor (p),
      bypass (p.parameterState(), parameters::globalBypassId),
      uiScale (p.session())
{
    setName ("Footer");
    bypass.onChange = [this] (bool) { tick (0.0); resized(); };
    output.makeDraggable();
    outputGainAttachment = std::make_unique<juce::SliderParameterAttachment> (
        *p.parameterState().getParameter (parameters::outputGainId), output.outputGain());
    output.outputGain().onValueChange = [this] { tick (0.0); };
    int order = 0;
    for (juce::Component* child : { static_cast<juce::Component*> (&bypass), static_cast<juce::Component*> (&output), static_cast<juce::Component*> (&uiScale) })
    {
        addAndMakeVisible (*child);
        child->setExplicitFocusOrder (++order);
    }
    tick (0.0);
}

void Footer::tick (double)
{
    const auto settings = processor.heldSettings();
    const auto text = plugkit::ui::outputReadoutText (settings.outputGainDb);
    if (output.getButtonText() != text)
    {
        output.setButtonText (text);
        resized();
    }
    output.setNotApplied (settings.globalBypass);
}

void Footer::resized()
{
    auto row = getLocalBounds().reduced (inset, 0);
    row = row.withSizeKeepingCentre (row.getWidth(), buttonSize);
    bypass.setBounds (row.removeFromLeft (bypass.getIdealWidth()));
    row.removeFromLeft (plugkit::ui::FooterBypass::gap);
    uiScale.setBounds (row.removeFromRight (buttonSize));
    row.removeFromRight (gap);
    output.setBounds (row.removeFromRight (std::max (outputWidth, output.getIdealWidth())));
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : EditorShell (p, p.session(), { "@PRODUCT@", parameters::globalBypassId }), footerComponent (p)
{
    bodyComponent.setName ("Body");
    content().addAndMakeVisible (bodyComponent);
    bodyComponent.setExplicitFocusOrder (firstFocusOrder);
    footerComponent.uiScaleMenu().onPicked = [this] (int) { applyUiScale(); };
    open (footerComponent);
}

void PluginEditor::layOutBody (juce::Rectangle<int> area)
{
    bodyComponent.setBounds (area);
}

} // namespace @NAME@
