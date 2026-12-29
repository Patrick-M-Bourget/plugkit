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
             .item = [name] (int index) { return name (index, true); },
             .reserveValues = { "External" } };
}

void FooterSelector::initialise()
{
    setName (label);
    box.setInlineLabel (label);
    box.setChevron (staple::TextChip::footerChevron (8.0f));
    setFooterPadding (0);
    box.setTextIsValue (true);
    addAndMakeVisible (box);
}

void FooterSelector::setFooterPadding (int reduction)
{
    const float delta = static_cast<float> (reduction) * 0.5f;
    box.setPadding (juce::jmax (2.0f, tokens::footer::selectorPaddingLeft - delta),
                    juce::jmax (2.0f, tokens::footer::selectorPaddingRight - delta));
}

int FooterSelector::labelWidth() const { return staple::textWidth (labelFont(), label); }

void FooterSelector::alignLabelsWith (FooterSelector& other)
{
    const int column = std::max (labelWidth(), other.labelWidth());
    box.setInlineLabel (label, column);
    other.box.setInlineLabel (other.label, column);
}

int FooterSelector::getIdealWidth() const { return box.widestIdealWidth(); }

void FooterSelector::resized() { box.setBounds (getLocalBounds()); }

} // namespace plugkit::ui
