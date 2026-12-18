#include "PluginEditor.h"

#include "Parameters.h"

namespace @NAME@
{

namespace
{
plugkit::ui::PluginFooter::Config footerConfig (PluginProcessor& p)
{
    return plugkit::ui::PluginFooter::Config::gainOnly (p.parameterState(), parameters::outputGainId, parameters::globalBypassId);
}
} // namespace

Footer::Footer (PluginProcessor& p) : PluginFooter (p, p.parameterState(), p.session(), footerConfig (p)) {}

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
