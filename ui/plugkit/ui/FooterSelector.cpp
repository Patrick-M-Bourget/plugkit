// New in plugkit, lifted from eq1's plugin/FooterBar.cpp and plugin/AnalyzerPopover.cpp (eq1 at 87399bc); listed in
// eq1#231.

#include "FooterSelector.h"

#include "staple/Fonts.h"
#include "staple/Tokens.h"

#include <utility>

namespace plugkit::ui
{

namespace
{
namespace tokens = staple::tokens;

staple::ChoiceChip::Config filled (staple::ChoiceChip::Config config)
{
    config.look = staple::TextChip::Look::filled;
    return config;
}

juce::Font labelFont() { return staple::font (tokens::size::fs3); }
} // namespace

FooterSelector::FooterSelector (juce::RangedAudioParameter& parameter, EditHistory& history, const juce::String& l,
                                staple::ChoiceChip::Config config)
    : label (l), box (parameter, history, filled (std::move (config)))
{
    initialise();
}

FooterSelector::FooterSelector (const juce::String& l, juce::StringArray names, std::function<int()> read,
                                std::function<void (int)> write, EditHistory* history, const juce::String& title)
    : label (l), box (title.isEmpty() ? l : title, std::move (names), std::move (read), std::move (write), history, tokens::size::fs3)
{
    initialise();
}

void FooterSelector::initialise()
{
    setName (label);
    box.setChevron (staple::TextChip::footerChevron (10.0f));
    box.setPadding (tokens::footer::selectorPaddingLeft, tokens::footer::selectorPaddingRight);
    box.setTextIsValue (true);
    addAndMakeVisible (box);
}

int FooterSelector::labelWidth() const { return juce::jmax (labelColumn, staple::textWidth (labelFont(), label)); }

void FooterSelector::alignLabelsWith (FooterSelector& other)
{
    labelColumn = other.labelColumn = juce::jmax (labelWidth(), other.labelWidth());
    resized();
    other.resized();
}

int FooterSelector::getIdealWidth() const { return labelWidth() + tokens::footer::labelGap + box.widestIdealWidth(); }

void FooterSelector::paint (juce::Graphics& g)
{
    g.setColour (tokens::colour::text2.withMultipliedAlpha (box.isEnabled() ? 1.0f : tokens::motion::disabledAlpha));
    g.setFont (labelFont());
    g.drawText (label, getLocalBounds().withWidth (labelWidth()), juce::Justification::centredLeft, false);
}

void FooterSelector::resized()
{
    auto area = getLocalBounds();
    area.removeFromLeft (labelWidth() + tokens::footer::labelGap);
    box.setBounds (area);
}

} // namespace plugkit::ui
