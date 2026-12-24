// New in plugkit, lifted from eq1's plugin/OutputPopover.cpp (eq1 at dbb1127): OutputPopover's openFrom and tick, as
// FooterPopoverFrame's, and its OutputToggle; attachTo is eq1's plugin/FooterBar.cpp's wiring of its Output readout to
// the popover (eq1 at 9f171ae). Listed in eq1#231.

#include "FooterPopoverFrame.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace
{
namespace size = staple::tokens::size;
} // namespace

OutputToggle::OutputToggle (const juce::String& title, std::optional<staple::Icon> i, const juce::String& letter)
    : juce::Button (title), icon (i)
{
    setClickingTogglesState (true);
    setHasFocusOutline (true);
    setMouseClickGrabsKeyboardFocus (false);
    setTitle (title);
    setButtonText (letter);
}

void OutputToggle::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto ink = surface.paint (g, highlighted, down, true, getToggleState());
    if (icon)
        staple::drawIcon (g, *icon, bounds.withSizeKeepingCentre (15.0f, 15.0f), ink);
    else
    {
        g.setFont (staple::font (size::fs4, staple::Weight::semiBold));
        g.setColour (ink);
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
}

FooterPopoverFrame::FooterPopoverFrame (bool right) : EditorTick::Client (static_cast<juce::Component&> (*this)), alignRight (right) {}

FooterPopoverFrame::~FooterPopoverFrame() = default;

void FooterPopoverFrame::openFrom (juce::Component& readout)
{
    followProcessor();
    open (readout, Placement::above);
    positionAtOpener (Placement::above, alignRight);
}

void FooterPopoverFrame::attachTo (FooterReadout& readout, juce::Component& footer)
{
    readout.setOpen (false);
    readout.onClick = [this, &readout] {
        if (isOpen())
            close();
        else
        {
            openFrom (readout);
            readout.setOpen (isOpen());
        }
    };
    onClose = [this, &footer, &readout] {
        readout.setOpen (false);
        footer.addChildComponent (*this);
    };
    footer.addChildComponent (*this);
}

void FooterPopoverFrame::tick (double)
{
    if (isOpen())
    {
        followProcessor();
        positionAtOpener (Placement::above, alignRight);
    }
}

} // namespace plugkit::ui
