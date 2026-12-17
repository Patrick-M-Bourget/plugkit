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
    const auto base = staple::LookAndFeel::surface (*this, colour::refinedFaceEdge).darker (0.32f);
    juce::Path lower;
    lower.addRoundedRectangle (bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                               5.0f, 5.0f, false, false, true, true);
    g.setGradientFill (juce::ColourGradient::vertical (base, 0.0f, base.darker (0.14f), bounds.getBottom()));
    g.fillPath (lower);
    if (! open)
    {
        g.setFont (staple::font (size::fs1));
        g.setColour (colour::text3);
        g.drawText ("Help", area.withRight (area.getRight() + 8.0f), juce::Justification::centredRight, false);
        return;
    }

    // A small information mark sits directly beneath the bypass glyph.
    const auto accent = staple::LookAndFeel::accent (*this, colour::text1);
    const float x = footer::inset + footer::itemHeight * 0.5f;
    const float y = bounds.getCentreY() - 1.0f;
    g.setColour (help.isEmpty() ? colour::text3 : accent.withMultipliedAlpha (0.8f));
    g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.0f);
    g.fillEllipse (x - 0.75f, y - 3.0f, 1.5f, 1.5f);
    g.fillRoundedRectangle (x - 0.6f, y - 0.5f, 1.2f, 3.5f, 0.6f);
    area.removeFromLeft (footer::inset + footer::itemHeight + footer::gap);
    area.translate (0.0f, -1.0f);
    if (help.isEmpty())
    {
        g.setFont (staple::font (size::fs2));
        g.setColour (colour::text3);
        g.drawText (idleText, area, juce::Justification::centredLeft, true);
        return;
    }
    if (help.title.isNotEmpty())
    {
        const auto titleFont = staple::font (size::fs2, staple::Weight::medium);
        const float titleWidth = std::min (area.getWidth() * 0.36f, static_cast<float> (staple::textWidth (titleFont, help.title)) + 1.0f);
        g.setFont (titleFont);
        g.setColour (colour::text1);
        g.drawText (help.title, area.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
        area.removeFromLeft (10.0f);
    }
    g.setFont (staple::font (size::fs2));
    g.setColour (colour::text2);
    g.drawText (help.text, area, juce::Justification::centredLeft, true);
}

} // namespace plugkit::ui
