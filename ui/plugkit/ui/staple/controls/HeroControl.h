#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, its text in eq1's look (tokens::readout).

#include "Knob.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// One of a main row's large controls: a large knob with its title under it, a step larger than a small knob's name
// (paintKnobName), with words at the knob's two ends where they help (gate1's "Tight" and "Natural"). Its value shows in
// the Knob Readout (as the owner sets it, else the knob's own text), and its hint, what it does, is its help
// (staple::setHelp), which the help strip shows. The owner attaches the knob and sets the value's text. Its width is the
// owner's (each plugin's row lays it out).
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

    static constexpr int titleHeight = 18, gap = 4;
    // How far the ends' words keep from the knob's centre line: endGap where they have the room, down to minEndGap when
    // a word needs more of its half of the column.
    static constexpr float endGap = 12.0f, minEndGap = 4.0f;
    int idealHeight() const { return dial.getIdealSize() + gap + titleHeight; }
    // Where the title's line starts, from the top.
    int titleTop() const { return dial.getIdealSize() + gap; }

private:
    Knob dial;
    juce::Component titleSpot;
    juce::String title, value, hint, lowEnd, highEnd;
    float diameter;
};

} // namespace staple
