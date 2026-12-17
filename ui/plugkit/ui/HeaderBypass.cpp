// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at 87399bc); see HeaderBypass.h.

#include "HeaderBypass.h"
#include "staple/Help.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// The label ends labelGap px before the button.
constexpr int labelGap = 8;
const juce::String labelText { "Bypassed" };

juce::Font labelFont() { return staple::font (size::fs3, staple::Weight::medium); }
int labelWidth() { return staple::textWidth (labelFont(), labelText); }
} // namespace

HeaderBypass::HeaderBypass (juce::AudioProcessorValueTreeState& state, const juce::String& globalBypassId)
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

HeaderBypass::~HeaderBypass() { power.onStateChange = nullptr; }

int HeaderBypass::getIdealWidth() const { return buttonSize + (labelShown ? labelGap + labelWidth() : 0); }

void HeaderBypass::show()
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

void HeaderBypass::paint (juce::Graphics& g)
{
    if (! labelShown || getWidth() < getIdealWidth())
        return;
    g.setFont (labelFont());
    g.setColour (colour::stateOff.withMultipliedAlpha (labelFade.value()));
    g.drawText (labelText, 0, 0, labelWidth(), getHeight(), juce::Justification::centredLeft, false);
}

void HeaderBypass::resized()
{
    power.setBounds (getLocalBounds().removeFromRight (buttonSize).withSizeKeepingCentre (buttonSize, buttonSize));
}

} // namespace plugkit::ui
