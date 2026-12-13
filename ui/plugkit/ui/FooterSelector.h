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

// A footer's selector in eq1's style: its label in text-2, then its choice in a filled box with an upward chevron,
// tokens::footer::labelGap apart ("Style", then "Tape" in its box). The box is a staple::ChoiceChip of the parameter,
// filled, so its menu, keys, undo steps and screen reader name are a ChoiceChip's; the label is drawn, not focusable,
// as the box carries the name. While the box is disabled the label dims with it.
class FooterSelector final : public juce::Component
{
public:
    FooterSelector (juce::RangedAudioParameter& parameter, EditHistory& history, const juce::String& label,
                    staple::ChoiceChip::Config config = {});

    // The label, the gap and the box as wide as its widest choice, so it keeps one width whichever it shows.
    int getIdealWidth() const;
    staple::ChoiceChip& chip() { return box; }
    const juce::String& getLabel() const { return label; }

    void paint (juce::Graphics& g) override;
    void resized() override;
    void enablementChanged() override { repaint(); }

private:
    int labelWidth() const;

    const juce::String label;
    staple::ChoiceChip box;
};

} // namespace plugkit::ui
