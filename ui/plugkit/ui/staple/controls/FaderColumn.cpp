// New in plugkit, for limiter1: see FaderColumn.h.

#include "FaderColumn.h"

#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../Help.h"
#include "../Tokens.h"

namespace staple
{

FaderColumn::FaderColumn (const juce::String& name, const juce::String& hint, double lowDb, double topDb)
    : slider (lowDb, topDb), title (name)
{
    setName (name);
    setTitle (name);
    slider.setName (name);
    slider.setTitle (name);
    slider.addListener (this);
    addAndMakeVisible (slider);
    setHelp (*this, hint);
}

FaderColumn::~FaderColumn() { slider.removeListener (this); }

juce::String FaderColumn::valueText() { return slider.getTextFromValue (slider.getValue()); }

void FaderColumn::setTray (const juce::String& text)
{
    tray = std::make_unique<PillButton> (text);
    tray->setCompact (std::nullopt);
    tray->setClickingTogglesState (true);
    tray->onClick = [this] {
        if (onTrayToggled != nullptr)
            onTrayToggled (tray->getToggleState());
    };
    addAndMakeVisible (*tray);
    resized();
}

void FaderColumn::setTrayOpen (bool open)
{
    if (tray != nullptr)
        tray->setToggleState (open, juce::dontSendNotification);
}

juce::Rectangle<int> FaderColumn::valueArea() const { return getLocalBounds().removeFromTop (valueHeight); }

juce::Rectangle<int> FaderColumn::nameArea() const
{
    auto area = getLocalBounds();
    if (tray != nullptr)
        area.removeFromBottom (trayHeight + trayGap);
    return area.removeFromBottom (nameHeight);
}

void FaderColumn::resized()
{
    auto area = getLocalBounds();
    if (tray != nullptr)
    {
        const auto foot = area.removeFromBottom (trayHeight);
        tray->setBounds (foot.withSizeKeepingCentre (std::min (foot.getWidth(), tray->idealWidth()), trayHeight));
        area.removeFromBottom (trayGap);
    }
    area.removeFromBottom (nameHeight + gap);
    area.removeFromTop (valueHeight + gap);
    slider.setBounds (area.withSizeKeepingCentre (faderWidth, area.getHeight()));
}

void FaderColumn::paint (juce::Graphics& g)
{
    g.setFont (readoutValueFont());
    g.setColour (isEnabled() ? tokens::colour::text1 : tokens::colour::text3);
    g.drawText (valueText(), valueArea(), juce::Justification::centred, false);
    paintKnobName (g, { title, isEnabled(), KnobName::Size::hero }, nameArea());
}

} // namespace staple
