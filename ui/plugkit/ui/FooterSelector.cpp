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

staple::ChoiceChip::Config FooterSelector::sidechainKey (const juce::AudioProcessor& processor)
{
    const auto name = [&processor] (int index, bool full) -> juce::String {
        if (index == 0) return "Internal";
        if (processor.getChannelCountOfBus (true, 1) > 0) return "External";
        return full ? "External (no sidechain bus)" : "No bus";
    };
    return { .text = [name] (int index) { return name (index, false); },
             .item = [name] (int index) { return name (index, true); } };
}

void FooterSelector::initialise()
{
    setName (label);
    box.setChevron (staple::TextChip::footerChevron (10.0f));
    setFooterPadding (0);
    box.setTextIsValue (true);
    addAndMakeVisible (box);
}

void FooterSelector::setFooterPadding (int reduction)
{
    const float delta = static_cast<float> (reduction) * 0.5f;
    box.setPadding (iconWidth + juce::jmax (4.0f, tokens::footer::selectorPaddingLeft - delta),
                    juce::jmax (4.0f, tokens::footer::selectorPaddingRight - delta));
}

int FooterSelector::labelWidth() const { return juce::jmax (labelColumn, staple::textWidth (labelFont(), label)); }

void FooterSelector::alignLabelsWith (FooterSelector& other)
{
    labelColumn = other.labelColumn = juce::jmax (labelWidth(), other.labelWidth());
    resized();
    other.resized();
}

int FooterSelector::getIdealWidth() const
{
    // A DAW can enable the external bus with the editor already open.
    // Leave room for External even if the selector initially says No bus.
    const int width = label == "Key" ? juce::jmax (box.widestIdealWidth(), box.widestIdealWidth ({ "External" }))
                                     : box.widestIdealWidth();
    return labelWidth() + (labelWidth() > 0 ? tokens::footer::labelGap : 0) + width;
}

void FooterSelector::paint (juce::Graphics& g)
{
    g.setColour (tokens::colour::text2.withMultipliedAlpha (box.isEnabled() ? 1.0f : tokens::motion::disabledAlpha));
    g.setFont (labelFont());
    g.drawText (label, getLocalBounds().withWidth (labelWidth()), juce::Justification::centredLeft, false);
}

void FooterSelector::resized()
{
    auto area = getLocalBounds();
    area.removeFromLeft (labelWidth() + (labelWidth() > 0 ? tokens::footer::labelGap : 0));
    box.setBounds (area);
}

} // namespace plugkit::ui
