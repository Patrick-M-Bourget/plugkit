#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, its text in eq1's look (tokens::readout).

#include "Knob.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// One of a main row's large controls: its title above, a large knob, its value under it a step larger than a small
// knob's, and a line saying what it does, with words at the knob's two ends where they help (gate1's "Tight" and
// "Natural"). The owner attaches the knob and sets the value's text. Its width is the owner's (each plugin's row lays it out).
class HeroControl final : public juce::Component
{
public:
    HeroControl (const juce::String& title, const juce::String& hint, float diameter);

    Knob& knob() { return dial; }
    void setValueText (const juce::String& text);
    void setHint (const juce::String& text);
    void setEnds (const juce::String& low, const juce::String& high);
    juce::String valueText() const { return value; }
    juce::String hintText() const { return hint; }

    void resized() override;
    void paint (juce::Graphics& g) override;

    static constexpr int titleHeight = 18, valueHeight = 20, hintHeight = 16, gap = 4;
    int idealHeight() const { return titleHeight + gap + dial.getIdealSize() + gap + valueHeight + hintHeight; }
    // Where the value's line starts, from the top.
    int valueTop() const { return titleHeight + gap + dial.getIdealSize() + gap; }

private:
    Knob dial;
    juce::String title, value, hint, lowEnd, highEnd;
    float diameter;
};

} // namespace staple
