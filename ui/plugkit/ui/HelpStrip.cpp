// New in plugkit.
#include "HelpStrip.h"
#include "EditorShell.h"
#include "staple/controls/Overlay.h"
#include "OutputMeter.h"
#include "OutputReadout.h"
#include "PeakMeter.h"
#include "staple/Help.h"
#include "staple/controls/Knob.h"

#include "staple/Fonts.h"
#include "staple/Painting.h"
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
    toggle.setWantsKeyboardFocus (true);
    staple::setHelp (toggle, "Show or hide help for the hovered or focused control", "Help");
    toggle.onClick = [this] {
        setOpen (! open);
        if (onToggle != nullptr)
            onToggle (open);
    };
    addAndMakeVisible (toggle);
    juce::Desktop::getInstance().addGlobalMouseListener (&watcher);
    showState();
}

HelpStrip::~HelpStrip()
{
    stopTimer();
    juce::Desktop::getInstance().removeGlobalMouseListener (&watcher);
}

void HelpStrip::setOpen (bool isOpen)
{
    if (isOpen == open)
        return;
    open = isOpen;
    showState();
    if (! open)
        stopTimer();
    else if (liveTarget != nullptr)
        timerCallback();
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

namespace
{
// A cropped editor can host its trays on a surrounding overlay. Standalone
// strips still watch only the component supplied by their caller.
juce::Component& helpScope (HelpStrip& strip, juce::Component& watched)
{
    if (strip.getParentComponent() == &watched && dynamic_cast<EditorShell*> (watched.getParentComponent()))
        return staple::overlayLayerFor (strip);
    return watched;
}
} // namespace

void HelpStrip::showHelpOf (const juce::Component* component)
{
    auto& scope = helpScope (*this, watched);
    auto shownNow = component != nullptr && (component == &scope || scope.isParentOf (component)) ? staple::helpAt (component, &scope)
                                                                                               : staple::Help {};
    // Read the displayed levels, never the audio source. Keep the action in
    // the same place as the figures change and leave the meter scale alone.
    juce::String reading;
    if (! shownNow.isEmpty())
    {
        if (auto* output = dynamic_cast<const OutputMeter*> (component))
            reading = output->peakReadout();
        else if (auto* peak = dynamic_cast<const PeakMeter*> (component))
        {
            const bool reduction = peak->config().kind == PeakMeter::Kind::reduction;
            reading = juce::String (reduction ? "Max " : "Peak ") + peak->numberText() + " " + peak->unit();
        }
    }
    // JUCE SafePointer needs a non-const Component, even for observation.
    // Compensation and synced times can change under a stationary pointer or keyboard focus.
    const bool trim = dynamic_cast<const OutputReadout*> (component) != nullptr && ! shownNow.isEmpty();
    const bool live = component != nullptr && ! shownNow.isEmpty() && component->getProperties().contains ("plugkitLiveHelp");
    liveTarget = trim || live || reading.isNotEmpty() ? const_cast<juce::Component*> (component) : nullptr;
    if (reading.isNotEmpty())
        shownNow.text += "    " + reading;
    if (open && liveTarget != nullptr)
    {
        if (! isTimerRunning()) startTimerHz (4);
    }
    else if (isTimerRunning())
        stopTimer();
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

void HelpStrip::timerCallback()
{
    auto* target = liveTarget.getComponent();
    showHelpOf (target != nullptr && target->isShowing() ? target : nullptr);
}

void HelpStrip::follow (const juce::MouseEvent& e)
{
    // A pointer over another window (another plugin's, the host's) leaves what this one last showed alone.
    auto& scope = helpScope (*this, watched);
    if (e.eventComponent == nullptr || ! (e.eventComponent == &scope || scope.isParentOf (e.eventComponent)))
        return;
    if (auto* knob = dynamic_cast<const staple::Knob*> (e.eventComponent))
        showHelpOf (knob->pointerHelpTarget());
    else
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
    // A soft shadow high in the row and
    // a little reflected light below suggest depth without drawing an edge.
    const auto well = bounds.reduced (static_cast<float> (footer::inset), 0.0f);
    if (! well.isEmpty())
    {
        const auto shade = [&] (float centreY, float height, juce::Colour tint) {
            const float radius = well.getWidth() * 0.5f;
            staple::fillSquashedRadial (g, well, { well.getCentreX(), centreY }, radius, height / radius, tint);
        };
        shade (5.0f, 5.0f, colour::shadow.withAlpha (0.42f));
        shade (9.0f, 9.0f, colour::shadow.withAlpha (0.23f));
        shade (bounds.getBottom() - 2.0f, 2.0f, colour::text1.withAlpha (0.025f));
    }
    area.removeFromLeft (footer::inset);
    area.translate (0.0f, -1.0f);
    if (line.isEmpty())
    {
        g.setFont (staple::font (size::fs2));
        g.setColour (colour::text3.withMultipliedAlpha (0.84f * alpha));
        g.drawText (idleText, area, juce::Justification::centredLeft, true);
        return;
    }
    if (line.title.isNotEmpty())
    {
        const auto titleFont = staple::font (size::fs2, staple::Weight::medium);
        const float titleWidth = std::min (area.getWidth() * 0.36f, static_cast<float> (staple::textWidth (titleFont, line.title)) + 1.0f);
        g.setFont (titleFont);
        g.setColour (colour::text1.withMultipliedAlpha (0.9f * alpha));
        g.drawText (line.title, area.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
        area.removeFromLeft (10.0f);
    }
    g.setFont (staple::font (size::fs2));
    g.setColour (colour::text2.withMultipliedAlpha (alpha));
    g.drawText (line.text, area, juce::Justification::centredLeft, true);
}

} // namespace plugkit::ui
