// New in plugkit.
#include "HelpStrip.h"
#include "staple/Help.h"

#include "staple/Fonts.h"
#include "staple/LookAndFeel.h"
#include "staple/Tokens.h"

namespace plugkit::ui
{

namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

HelpStrip::HelpStrip (juce::Component& w) : watched (w), toggle ("Hide help", staple::Icon::dropdown)
{
    setName ("Help strip");
    setTitle ("Help");
    toggle.setIconSize (10.0f);
    toggle.setRestColour (colour::text3);
    toggle.setWantsKeyboardFocus (false);
    staple::setHelp (toggle, "Hides or shows this strip, which says what the control under the pointer does", "Help");
    toggle.onClick = [this] {
        setOpen (! open);
        if (onToggle != nullptr)
            onToggle (open);
    };
    addAndMakeVisible (toggle);
    juce::Desktop::getInstance().addGlobalMouseListener (&watcher);
    showState();
}

HelpStrip::~HelpStrip() { juce::Desktop::getInstance().removeGlobalMouseListener (&watcher); }

void HelpStrip::setOpen (bool isOpen)
{
    if (isOpen == open)
        return;
    open = isOpen;
    showState();
}

void HelpStrip::showState()
{
    // Open, its chevron points down, the way it closes; closed, up, the way it opens.
    toggle.setButtonText (open ? "Hide help" : "Show help");
    toggle.setTitle (open ? "Hide help" : "Show help");
    toggle.setIconRotation (open ? 0.0f : juce::MathConstants<float>::pi);
    resized();
    repaint();
}

void HelpStrip::showHelpOf (const juce::Component* component)
{
    auto shownNow = component != nullptr && (component == &watched || watched.isParentOf (component)) ? staple::helpAt (component, &watched)
                                                                                                      : staple::Help {};
    if (shownNow == help)
        return;
    help = std::move (shownNow);
    if (open)
        repaint();
}

void HelpStrip::follow (const juce::MouseEvent& e)
{
    // A pointer over another window (another plugin's, the host's) leaves what this one last showed alone.
    if (e.eventComponent == nullptr || ! (e.eventComponent == &watched || watched.isParentOf (e.eventComponent)))
        return;
    showHelpOf (e.eventComponent);
}

void HelpStrip::resized()
{
    const int side = getHeight();
    toggle.setBounds (getLocalBounds().removeFromRight (side + 4));
}

void HelpStrip::mouseUp (const juce::MouseEvent& e)
{
    // Closed, the whole lip opens it.
    if (! open && getLocalBounds().contains (e.getPosition()))
        toggle.triggerClick();
}

void HelpStrip::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().withTrimmedRight (toggle.getWidth()).toFloat();
    g.setColour (staple::LookAndFeel::themed (*this, staple::LookAndFeel::fillId, colour::fill1));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    if (! open)
    {
        g.setFont (staple::font (size::fs1));
        g.setColour (colour::text3);
        g.drawText ("Help", area.withTrimmedRight (2.0f), juce::Justification::centredRight, false);
        return;
    }
    area.removeFromLeft (10.0f);
    if (help.isEmpty())
    {
        g.setFont (staple::font (size::fs2));
        g.setColour (colour::text3);
        g.drawText (idleText, area, juce::Justification::centredLeft, true);
        return;
    }
    const auto titleFont = staple::font (size::fs2, staple::Weight::medium);
    const float titleWidth = static_cast<float> (staple::textWidth (titleFont, help.title));
    g.setFont (titleFont);
    g.setColour (staple::LookAndFeel::accent (*this, colour::text1));
    g.drawText (help.title, area.removeFromLeft (titleWidth), juce::Justification::centredLeft, false);
    area.removeFromLeft (10.0f);
    g.setFont (staple::font (size::fs2));
    g.setColour (colour::text2);
    g.drawText (help.text, area, juce::Justification::centredLeft, true);
}

} // namespace plugkit::ui
