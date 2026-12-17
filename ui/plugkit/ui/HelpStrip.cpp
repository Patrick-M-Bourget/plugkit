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
    reveal.apply = [this] (float opacity) {
        if (opacity <= 0.0f && ! outgoing.isEmpty())
        {
            outgoing = {};
            reveal.towards (1.0f);
        }
        repaint();
    };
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
    outgoing = {};
    reveal.jump (1.0f);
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
    // Keep the old line while crossing a gap. A new control can take over
    // immediately without flashing the idle prompt or overlapping two labels.
    const bool animate = open && isShowing();
    const bool fromIdle = help.isEmpty() && outgoing.isEmpty();
    outgoing = animate && shownNow.isEmpty() ? std::move (help) : staple::Help {};
    help = std::move (shownNow);
    if (! animate)
        reveal.jump (1.0f);
    else if (! outgoing.isEmpty())
        reveal.towards (0.0f);
    else
    {
        if (fromIdle || reveal.value() < 0.45f) reveal.jump (0.45f);
        reveal.towards (1.0f);
    }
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
    // Both states line up with the UI Scale icon above.
    toggle.setBounds (getLocalBounds().removeFromRight (2 * staple::tokens::footer::inset + staple::tokens::footer::itemHeight));
}

void HelpStrip::mouseUp (const juce::MouseEvent& e)
{
    // Closed, the whole lip opens it.
    if (! open && getLocalBounds().contains (e.getPosition()))
        toggle.triggerClick();
}

void HelpStrip::paint (juce::Graphics& g)
{
    namespace footer = staple::tokens::footer;
    const auto bounds = getLocalBounds().toFloat();
    auto area = bounds.withTrimmedRight (static_cast<float> (toggle.getWidth()));
    // Like the EQ meter, draw only the information over the parent surface.
    if (! open)
    {
        g.setFont (staple::font (size::fs1));
        g.setColour (colour::text3);
        g.drawText ("Help", area.withRight (area.getRight() + 8.0f), juce::Justification::centredRight, false);
        return;
    }

    const auto& line = outgoing.isEmpty() ? help : outgoing;
    const float alpha = reveal.value();
    // A small information mark sits directly beneath the bypass glyph.
    const auto accent = staple::LookAndFeel::accent (*this, colour::text1);
    const float x = footer::inset + footer::itemHeight * 0.5f;
    const float y = bounds.getCentreY() - 1.0f;
    g.setColour (line.isEmpty() ? colour::text3.withMultipliedAlpha (0.8f) : accent.withMultipliedAlpha (0.8f * alpha));
    g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.0f);
    g.fillEllipse (x - 0.75f, y - 3.0f, 1.5f, 1.5f);
    g.fillRoundedRectangle (x - 0.6f, y - 0.5f, 1.2f, 3.5f, 0.6f);
    area.removeFromLeft (footer::inset + footer::itemHeight + footer::gap);
    area.translate (0.0f, -1.0f);
    if (line.isEmpty())
    {
        g.setFont (staple::font (size::fs2));
        g.setColour (colour::text3.withMultipliedAlpha (alpha));
        g.drawText (idleText, area, juce::Justification::centredLeft, true);
        return;
    }
    if (line.title.isNotEmpty())
    {
        const auto titleFont = staple::font (size::fs2, staple::Weight::medium);
        const float titleWidth = std::min (area.getWidth() * 0.36f, static_cast<float> (staple::textWidth (titleFont, line.title)) + 1.0f);
        g.setFont (titleFont);
        g.setColour (colour::text1.withMultipliedAlpha (alpha));
        g.drawText (line.title, area.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
        area.removeFromLeft (10.0f);
    }
    g.setFont (staple::font (size::fs2));
    g.setColour (colour::text2.withMultipliedAlpha (alpha));
    g.drawText (line.text, area, juce::Justification::centredLeft, true);
}

} // namespace plugkit::ui
