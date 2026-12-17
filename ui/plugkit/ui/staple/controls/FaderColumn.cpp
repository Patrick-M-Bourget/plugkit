// New in plugkit, for limiter1: see FaderColumn.h.

#include "FaderColumn.h"

#include "LabelledKnob.h"

#include "../Fonts.h"
#include "../LookAndFeel.h"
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

juce::Rectangle<int> FaderColumn::valueArea() const { return riding ? juce::Rectangle<int>() : getLocalBounds().removeFromTop (valueHeight); }

void FaderColumn::setValueRides (bool rides)
{
    riding = rides;
    resized();
    repaint();
}

juce::Rectangle<float> FaderColumn::tagArea()
{
    if (! riding)
        return {};
    const auto fader = slider.getBounds().toFloat();
    const float y = fader.getY() + slider.thumbCentreY (slider.getValue());
    const float wide = static_cast<float> (textWidth (font (tokens::size::fs2, Weight::semiBold), valueText())) + 12.0f;
    return { fader.getRight() + tagGap, y - tagHeight / 2.0f, wide, tagHeight };
}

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
    if (riding)
    {
        area.removeFromTop (gap);
        slider.setBounds (area.withWidth (faderWidth).withX (area.getX() + gap));
        return;
    }
    area.removeFromTop (valueHeight + gap);
    slider.setBounds (area.withSizeKeepingCentre (faderWidth, area.getHeight()));
}

void FaderColumn::paint (juce::Graphics& g)
{
    if (riding)
    {
        // The tag beside the thumb: the value on a menu-coloured pill.
        const auto tag = tagArea();
        g.setColour (LookAndFeel::surface (*this, tokens::colour::menu).withAlpha (0.92f));
        g.fillRoundedRectangle (tag, tagHeight / 2.0f);
        g.setColour (LookAndFeel::accent (*this, tokens::colour::line2).withMultipliedAlpha (0.45f));
        g.drawRoundedRectangle (tag.reduced (0.5f), tagHeight / 2.0f, 1.0f);
        g.setFont (font (tokens::size::fs2, Weight::semiBold));
        g.setColour (isEnabled() ? LookAndFeel::ink (*this, tokens::colour::text1) : tokens::colour::text3);
        g.drawText (valueText(), tag, juce::Justification::centred, false);
    }
    else
    {
        g.setFont (readoutValueFont());
        g.setColour (isEnabled() ? LookAndFeel::ink (*this, tokens::colour::text1) : tokens::colour::text3);
        g.drawText (valueText(), valueArea(), juce::Justification::centred, false);
    }
    // Riding, the name sits under the fader, as the fader does at the column's left.
    auto name = nameArea();
    if (riding)
        name = name.withWidth (faderWidth + 2 * gap + 12).withX (std::max (0, slider.getX() - gap - 6));
    paintKnobName (g, { title, isEnabled(), KnobName::Size::hero, LookAndFeel::usesRefinedSurfaces (*this) }, name);
}

} // namespace staple
