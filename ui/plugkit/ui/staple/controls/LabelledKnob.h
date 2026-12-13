#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, with delay1's hint line and accent, its text in eq1's
// look (tokens::readout).

#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace staple
{

// The words around a knob in eq1's look, as the suite's knobs draw them: the knob's name over it and, under it, its
// value and a line saying what it does. A small knob's name is tokens::readout::label in readoutLabelFont and its
// value readoutValueFont; a hero's (a main row's large control) name is text2 in readoutValueFont and its value a step
// up, readoutHeroValueFont. While not live (switched off, disabled) the name and value are dimmed. LabelledKnob and
// HeroControl draw theirs with it, and so does a plugin's knob that is attached its own way (comp1's, under Comp
// Follow), so the suite's readouts never drift.
struct KnobReadout
{
    enum class Size
    {
        small,
        hero
    };
    juce::String label, value, hint;
    bool live = true;
    Size size = Size::small;
};
// Draws readout's name centred in labelArea, its value in valueArea and its hint, if any, in hintArea.
void paintKnobReadout (juce::Graphics& g, const KnobReadout& readout, juce::Rectangle<int> labelArea, juce::Rectangle<int> valueArea,
                       juce::Rectangle<int> hintArea);

// A small knob on one host parameter: its name above, the knob with its arc in its accent colour (curveMain unless
// set), its value under it and, where given, a line saying what it does; "Off" in grey while off() says so (a filter
// switched off), the knob dimmed. The knob is named, titled and tooltipped with the parameter's name, as a screen reader
// and a test find it. The value reads as reading() writes the parameter's plain value (the parameter's own text unless
// given), or as text() says where set.
class LabelledKnob final : public juce::Component
{
public:
    using Reading = std::function<juce::String (double plain)>;

    LabelledKnob (juce::RangedAudioParameter& parameter, const juce::String& label, float diameter, Reading reading = {},
                  const juce::String& hint = {});

    Knob& knob() { return dial; }
    juce::String valueText() const;
    juce::String hintText() const { return hint; }
    void setHint (const juce::String& text);
    void setAccent (juce::Colour colour);
    // While it says so, the value reads "Off", in grey.
    std::function<bool()> off;
    // In place of the parameter's own reading, where set.
    std::function<juce::String()> text;

    void resized() override;
    void paint (juce::Graphics& g) override;

    static constexpr int labelHeight = 16, valueHeight = 18, hintHeight = 14, gap = 4;
    // With the hint's line only where the knob was given one.
    int idealHeight() const;

private:
    juce::RangedAudioParameter& parameter;
    Knob dial;
    juce::SliderParameterAttachment attachment;
    juce::String label, hint;
    Reading reading;
    juce::Colour accent;
    bool hasHint;
};

} // namespace staple
