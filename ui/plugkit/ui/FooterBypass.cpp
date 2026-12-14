// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at 87399bc); see FooterBypass.h.

#include "FooterBypass.h"
#include "staple/Help.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// The label starts labelGap px after the button.
constexpr int labelGap = 8;
const juce::String labelText { "Bypassed" };

juce::Font labelFont() { return staple::font (size::fs3, staple::Weight::medium); }
int labelWidth() { return staple::textWidth (labelFont(), labelText); }
} // namespace

FooterBypass::FooterBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId)
    : labelFade (staple::tokens::motion::dur2Ms, 0.0f)
{
    setName ("Global Bypass");
    labelFade.apply = [this] (float) { repaint(); };
    power.setClickingTogglesState (true);
    power.setOffLook (true);
    power.setIconSize (14.0f);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, globalBypassId, power);
    if (auto* parameter = state.getParameter (globalBypassId))
        power.setTitle (parameter->getName (100));
    power.setTooltip ("Global Bypass (Cmd/Ctrl+B)");
    staple::setHelp (power, "Passes the input through unprocessed (Cmd/Ctrl+B)", "Global Bypass");
    power.onStateChange = [this] { show(); };
    addAndMakeVisible (power);
    show();
}

FooterBypass::~FooterBypass() { power.onStateChange = nullptr; }

int FooterBypass::getIdealWidth() const { return buttonSize + (labelShown ? labelGap + labelWidth() : 0); }

void FooterBypass::show()
{
    const bool on = power.getToggleState();
    if (on == labelShown)
        return;
    labelShown = on;
    labelFade.jump (0.0f);
    if (on)
        labelFade.towards (1.0f);
    repaint();
    if (onChange)
        onChange (on);
}

void FooterBypass::paint (juce::Graphics& g)
{
    if (! labelShown)
        return;
    g.setFont (labelFont());
    g.setColour (colour::stateOff.withMultipliedAlpha (labelFade.value()));
    g.drawText (labelText, power.getRight() + labelGap, 0, labelWidth(), getHeight(), juce::Justification::centredLeft, false);
}

void FooterBypass::resized()
{
    power.setBounds (getLocalBounds().removeFromLeft (buttonSize).withSizeKeepingCentre (buttonSize, buttonSize));
}

} // namespace plugkit::ui
