#include "SectionTab.h"
#include "../LookAndFeel.h"

#include "../Fonts.h"
#include "../Tokens.h"

namespace staple
{

namespace colour = tokens::colour;
namespace tab = tokens::tab;

void paintTabUnderline (juce::Graphics& g, juce::Rectangle<float> pill, float alpha, juce::Colour light)
{
    if (alpha <= 0.0f)
        return;
    const float left = pill.getX() + 3.0f, right = pill.getRight() - 3.0f;
    const float top = pill.getBottom() - 3.0f, bottom = pill.getBottom() + tab::glowDip;
    juce::Path line;
    line.startNewSubPath (left, top);
    line.quadraticTo (left + 6.0f, bottom, left + tab::glowCorner, bottom);
    line.lineTo (right - tab::glowCorner, bottom);
    line.quadraticTo (right - 6.0f, bottom, right, top);
    const auto stroke = [&] (float width, float a) {
        g.setColour (light.withMultipliedAlpha (a * alpha));
        g.strokePath (line, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    // The glow: wider, fainter strokes under the line.
    stroke (7.0f, 0.12f);
    stroke (4.0f, 0.25f);
    stroke (tab::glowWidth, 1.0f);
}

// The tab's face: its label or icon, lit in curveMain while toggled on, text1 while hovered.
class SectionTab::Face final : public juce::Button
{
public:
    explicit Face (const juce::String& name) : juce::Button (name)
    {
        setHasFocusOutline (true);
        setWantsKeyboardFocus (true);
    }

    std::optional<Icon> icon;

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
        {
            triggerClick();
            return true;
        }
        return juce::Button::keyPressed (key);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto* tabOwner = dynamic_cast<SectionTab*> (getParentComponent());
        const bool hover = highlighted || down || (tabOwner != nullptr && tabOwner->isMouseOverOrDragging (true));
        const auto ink = (tabOwner != nullptr && tabOwner->isActive()) ? staple::LookAndFeel::accent (*this, colour::curveMain) : (hover ? colour::text1 : colour::refinedLabel);
        const auto area = getLocalBounds().toFloat();
        if (icon.has_value())
        {
            drawIcon (g, *icon, juce::Rectangle<float> (tab::iconSize, tab::iconSize).withCentre (area.getCentre()), ink);
            return;
        }
        g.setColour (isEnabled() ? ink : ink.withMultipliedAlpha (tokens::readout::offAlpha));
        g.setFont (font (tokens::size::fs3, Weight::semiBold));
        g.drawText (getName(), area, juce::Justification::centred, false);
    }
};

SectionTab::SectionTab (const juce::String& name) : section (name), faceButton (std::make_unique<Face> (name))
{
    setName (name);
    setTitle (name);
    setFocusContainerType (FocusContainerType::focusContainer);
    faceButton->setTitle (name);
    faceButton->setRepaintsOnMouseActivity (true);
    faceButton->onStateChange = [this] { repaint(); };
    addAndMakeVisible (*faceButton);
    faceButton->onClick = [this] {
        if (chevron != nullptr)
            setOpen (! opened);
    };
    setRepaintsOnMouseActivity (true);
}

SectionTab::~SectionTab()
{
    if (card != nullptr)
        card->onCardClosed = nullptr;
}

void SectionTab::setCard (SlideOutPanel& panel, juce::Component& above, std::function<juce::Rectangle<int>()> within)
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
            faceButton->grabKeyboardFocus();
    };
}

juce::Button& SectionTab::face() { return *faceButton; }

void SectionTab::setIcon (std::optional<Icon> icon)
{
    faceButton->icon = icon;
    resized();
    repaint();
}

void SectionTab::setToggle (juce::RangedAudioParameter& parameter)
{
    faceButton->setClickingTogglesState (true);
    toggleAttachment = std::make_unique<juce::ButtonParameterAttachment> (parameter, *faceButton);
    faceButton->onClick = nullptr;
}

void SectionTab::setPower (juce::RangedAudioParameter& bypass)
{
    power = std::make_unique<IconButton> (section + " Bypass", Icon::power);
    power->setTitle (section + " Bypass");
    power->setOffLook (true);
    power->setClickingTogglesState (true);
    power->setIconSize (13.0f);
    power->onStateChange = [this] { repaint(); };
    powerAttachment = std::make_unique<juce::ButtonParameterAttachment> (bypass, *power);
    addAndMakeVisible (*power);
    power->setExplicitFocusOrder (1);
    faceButton->setExplicitFocusOrder (2);
    resized();
}

void SectionTab::setOpener (std::function<void (bool open)> onOpenChange)
{
    openChanged = std::move (onOpenChange);
    if (chevron == nullptr)
    {
        chevron = std::make_unique<IconButton> ("Show " + section, Icon::dropdown);
        chevron->setIconSize (13.0f);
        chevron->onClick = [this] { setOpen (! opened); };
        chevron->onStateChange = [this] { repaint(); };
        addAndMakeVisible (*chevron);
        chevron->setExplicitFocusOrder (3);
        faceButton->setExplicitFocusOrder (2);
    }
    showOpen();
    resized();
}

void SectionTab::setOpen (bool open)
{
    if (open == opened)
        return;
    const bool fromKeys = hasKeyboardFocus (true);
    opened = open;
    showOpen();
    if (card != nullptr)
    {
        if (opened && cardAbove != nullptr)
        {
            card->showAsCard (*cardAbove, cardWithin != nullptr ? cardWithin() : card->getParentComponent()->getLocalBounds(), this);
            if (fromKeys)
                if (auto* control = card->firstEditableControl()) control->grabKeyboardFocus();
        }
        else if (! opened)
            card->hideCard();
    }
    if (openChanged != nullptr)
        openChanged (opened);
    repaint();
}

void SectionTab::showOpen()
{
    if (chevron == nullptr)
        return;
    chevron->setTitle ((opened ? "Hide " : "Show ") + section);
    chevron->setRestColour (opened ? colour::text1 : colour::refinedLabel);
}

bool SectionTab::isActive() const
{
    return (power == nullptr || ! power->getToggleState())
        && (faceButton->getToggleState() || (isOn != nullptr && isOn()));
}

bool SectionTab::isLit() const
{
    return isEnabled() && (isActive() || opened || isMouseOverOrDragging (true));
}

int SectionTab::idealWidth() const
{
    if (faceButton->icon.has_value() && power == nullptr && chevron == nullptr)
        return static_cast<int> (tab::iconOnly);
    const float text = faceButton->icon.has_value()
                           ? tab::iconOnly
                           : juce::GlyphArrangement::getStringWidth (font (tokens::size::fs3, Weight::semiBold), section) + 24.0f;
    return juce::roundToInt (text + (power != nullptr ? tab::sideIcon : 0.0f) + (chevron != nullptr ? tab::sideIcon : 0.0f));
}

int SectionTab::idealHeight() { return static_cast<int> (tab::height + tab::glowDip + 4.0f); }

void SectionTab::resized()
{
    auto area = getLocalBounds().withHeight (static_cast<int> (tab::height));
    if (power != nullptr)
        power->setBounds (area.removeFromLeft (static_cast<int> (tab::sideIcon)));
    if (chevron != nullptr)
        chevron->setBounds (area.removeFromRight (static_cast<int> (tab::sideIcon)));
    faceButton->setBounds (area);
}

void SectionTab::paint (juce::Graphics& g)
{
    const auto pill = getLocalBounds().toFloat().withHeight (tab::height);
    // Keep the strip visible at rest. Expansion is independent of bypass.
    const auto surface = staple::LookAndFeel::surface (*this, colour::tabFill);
    const auto fill = surface.interpolatedWith (colour::text1, opened ? 0.075f : 0.045f);
    if (isEnabled() && (opened || isMouseOverOrDragging (true)))
    {
        g.setColour (fill.withMultipliedAlpha (0.85f));
        g.fillRoundedRectangle (pill, tab::radius);
    }
}

} // namespace staple
