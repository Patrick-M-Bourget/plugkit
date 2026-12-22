// New in plugkit (plugkit#346).
#include "SectionIcons.h"

#include "../Help.h"

namespace staple
{

namespace colour = tokens::colour;
namespace icons = tokens::sectionIcons;

SectionIcons::SectionIcons (const juce::String& name)
    : plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)), section (name),
      clear ("Clear " + name, Icon::close), power (name + " Bypass", Icon::power), open ("Show " + name, Icon::dynamicsOpen)
{
    setName (name);
    setTitle (name);
    setFocusContainerType (FocusContainerType::focusContainer);
    setInterceptsMouseClicks (false, true);

    clear.setTitle ("Clear " + name);
    clear.setIconSize (icons::clearSize);
    clear.onClick = [this] {
        if (onClear != nullptr)
            onClear();
        // Cleared, the section does nothing: it closes, and the row goes.
        if (isOn != nullptr && ! isOn())
            setOpen (false);
        refresh();
    };
    power.setTitle (name + " Bypass");
    power.setClickingTogglesState (true);
    power.setOffLook (true);
    power.setRestColour (colour::text2);
    power.setIconSize (icons::powerSize);
    open.setIconSize (icons::openSize);
    open.onClick = [this] { setOpen (! opened); };

    int order = 0;
    for (auto* button : { &clear, &power, &open })
    {
        button->setExplicitFocusOrder (++order);
        addAndMakeVisible (*button);
    }
    setHelp (clear, "Puts every " + name + " setting back, so it does nothing", "Clear " + name);
    setHelp (power, "Turns " + name + " off, keeping its settings", name + " Bypass");
    setHelp (open, "Shows or hides " + name, name);
    showOpen();
}

SectionIcons::~SectionIcons()
{
    if (card != nullptr)
        card->onCardClosed = nullptr;
}

void SectionIcons::attachBypass (juce::RangedAudioParameter& bypass)
{
    bypassAttachment = std::make_unique<juce::ButtonParameterAttachment> (bypass, power);
}

void SectionIcons::setCard (SlideOutPanel& panel, juce::Component& above, std::function<juce::Rectangle<int>()> within)
{
    card = &panel;
    cardAbove = &above;
    cardWithin = std::move (within);
    card->onCardClosed = [this] {
        if (! opened)
            return;
        const bool focusInside = card->closedWithFocus();
        setOpen (false);
        if (focusInside)
            open.grabKeyboardFocus();
    };
}

void SectionIcons::setOpen (bool shouldOpen)
{
    const bool changed = shouldOpen != opened;
    opened = shouldOpen;
    showOpen();
    if (card != nullptr)
    {
        if (opened && cardAbove != nullptr)
        {
            const bool fromKeys = open.hasKeyboardFocus (false);
            card->showAsCard (*cardAbove, cardWithin != nullptr ? cardWithin() : card->getParentComponent()->getLocalBounds(), this);
            if (fromKeys)
                if (auto* control = card->firstEditableControl()) control->grabKeyboardFocus();
        }
        else if (! opened)
            card->hideCard();
    }
    if (changed && onOpenChange != nullptr)
        onOpenChange (opened);
    refresh();
}

void SectionIcons::showOpen()
{
    open.setTitle ((opened ? "Hide " : "Show ") + section);
    open.setIconRotation (opened ? juce::MathConstants<float>::pi : 0.0f);
    open.setRestColour (opened ? colour::text1 : colour::text3);
}

bool SectionIcons::shouldShow() const { return isOn == nullptr || isOn() || opened; }

void SectionIcons::refresh()
{
    const bool show = shouldShow();
    if (show && ! isVisible())
        juce::Desktop::getInstance().getAnimator().fadeIn (this, tokens::motion::dur2Ms);
    else if (! show && isVisible())
        setVisible (false);
}

int SectionIcons::idealWidth() { return 3 * icons::icon + 2 * icons::gap; }

void SectionIcons::resized()
{
    int x = (getWidth() - idealWidth()) / 2;
    for (auto* button : { &clear, &power, &open })
    {
        button->setBounds (x, (getHeight() - icons::icon) / 2, icons::icon, icons::icon);
        x += icons::icon + icons::gap;
    }
}

} // namespace staple
