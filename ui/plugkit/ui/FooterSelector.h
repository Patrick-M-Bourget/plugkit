#pragma once

// New in plugkit, lifted from eq1's plugin/FooterBar.cpp and plugin/AnalyzerPopover.cpp (eq1 at 87399bc): the look of
// its Analyzer label and button, as the selector every plugin's footer shows a choice parameter with; listed in
// eq1#231.

#include "EditHistory.h"
#include "staple/controls/ChoiceChip.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui
{

// One choice with a quiet label and down chevron. The chip owns keyboard focus, menu and accessible
// name for both parameters and editor preferences. A disabled choice dims its label too.
class FooterSelector final : public juce::Component
{
public:
    FooterSelector (juce::RangedAudioParameter& parameter, EditHistory& history, const juce::String& label,
                    staple::ChoiceChip::Config config = {});

    // Editor preferences and non-automatable session settings use the same label, menu and keys.
    FooterSelector (const juce::String& label, juce::StringArray names, std::function<int()> read, std::function<void (int)> write,
                    EditHistory* history = nullptr, const juce::String& accessibleTitle = {});

    // A choice that recalls several settings needs a deliberate menu pick. Keep
    // Space and Return available without applying intermediate presets on arrow keys.
    static staple::ChoiceChip::Config presetChoice (staple::ChoiceChip::Config options = {})
    {
        options.steps = false;
        return options;
    }

    // Internal (0) / External (1). Report bus availability without inferring a route from audio levels.
    static staple::ChoiceChip::Config sidechainKey (const juce::AudioProcessor& processor);

    // The label, the gap and the box as wide as its widest choice, so it keeps one width whichever it shows.
    int getIdealWidth() const;
    // Align adjacent rows in a popover before measuring its width.
    void alignLabelsWith (FooterSelector& other);
    // Preserve the space for a leading glyph even when the footer tightens the text insets.
    void reserveIcon (float width) { iconWidth = width; setFooterPadding (0); }
    void setFooterPadding (int reduction);
    staple::ChoiceChip& chip() { return box; }
    const juce::String& getLabel() const { return label; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void enablementChanged() override { repaint(); }

private:
    void initialise();
    int labelWidth() const;

    float iconWidth = 0;
    int labelColumn = 0;
    const juce::String label;
    staple::ChoiceChip box;
};

} // namespace plugkit::ui
