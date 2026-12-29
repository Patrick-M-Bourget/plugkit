// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at 87399bc); see HeaderBypass.h.

#include "HeaderBypass.h"
#include "staple/Help.h"

namespace plugkit::ui
{

HeaderBypass::HeaderBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId)
{
    setName ("Global Bypass");
    power.setClickingTogglesState (true);
    power.setOffLook (true);
    // Only the global bypass carries a red alert. Local power follows the product accent.
    power.setColour (juce::TextButton::textColourOnId, staple::tokens::colour::stateOff);
    power.setColour (juce::TextButton::buttonOnColourId, staple::tokens::colour::stateOffBg);
    power.setIconSize (14.0f);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, globalBypassId, power);
    if (auto* parameter = state.getParameter (globalBypassId))
        power.setTitle (parameter->getName (100));
    power.setTooltip ("Global Bypass (Cmd/Ctrl+B)");
    staple::setHelp (power, "Passes the input through unprocessed (Cmd/Ctrl+B)", "Global Bypass");
    addAndMakeVisible (power);
}

void HeaderBypass::resized()
{
    power.setBounds (getLocalBounds().removeFromRight (buttonSize).withSizeKeepingCentre (buttonSize, buttonSize));
}

} // namespace plugkit::ui
