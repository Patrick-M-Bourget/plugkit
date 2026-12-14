// New in plugkit: the footer's Advanced toggle (FooterAdvanced.h).

#include "FooterAdvanced.h"
#include "staple/Help.h"

namespace plugkit::ui
{

namespace
{
namespace colour = staple::tokens::colour;

// eq1's footer chevron (its Analyzer button's): 10 px, 8 px after the text, at 60 %.
staple::TextChip::Chevron chevronFor (bool open) { return { open ? staple::Icon::dropdown : staple::Icon::chevronUp, 10.0f, 8.0f, 0.6f }; }
} // namespace

FooterAdvanced::FooterAdvanced() : staple::TextChip ("Advanced", Look::plain)
{
    setName ("Advanced controls");
    setTitle ("Advanced controls");
    setClickingTogglesState (true);
    setWantsKeyboardFocus (true);
    staple::setHelp (*this, "Shows or hides the fine-tuning controls", "Advanced");
    setPadding (staple::tokens::footer::selectorPaddingLeft, staple::tokens::footer::selectorPaddingRight);
    onClick = [this] {
        showState();
        if (onToggle)
            onToggle (getToggleState());
    };
    showState();
}

void FooterAdvanced::setOpen (bool open)
{
    setToggleState (open, juce::dontSendNotification);
    showState();
}

void FooterAdvanced::showState()
{
    const bool open = getToggleState();
    setChevron (chevronFor (open));
    setTooltip (open ? "Hide the fine-tuning controls" : "Show the fine-tuning controls");
    repaint();
}

void FooterAdvanced::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    if (getToggleState())
    {
        g.setColour (colour::fill2);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), staple::tokens::size::r2);
    }
    staple::TextChip::paintButton (g, highlighted && ! getToggleState(), down && ! getToggleState());
}

} // namespace plugkit::ui
