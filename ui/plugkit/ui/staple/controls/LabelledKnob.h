#pragma once

// New in plugkit, lifted from gate1's plugin/Body.h (gate1 at bb30112) and delay1's plugin/Controls.h (delay1 at
// 7ada278), which had each copied it: one version for the suite, with delay1's hint line and accent, its text in eq1's
// look (tokens::readout).

#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace staple
{

// The words around a knob in eq1's look, as the suite's knobs draw them (Pat, 2026-12-13: one label and tooltip system,
// eq1's): only the knob's name, under it. Its value shows in its Knob Readout while the pointer is over it or it is
// dragged (a double-click there types one, a double-click on the knob resets it), and what it does in the help strip
// (plugkit/ui/HelpStrip.h, staple::setHelp). A small knob's name is tokens::readout::label in readoutLabelFont, as eq1's
// Band panel names its knobs; a hero's (a main row's large control) is text2 in readoutValueFont. While not live
// (switched off, disabled) the name is dimmed. LabelledKnob and HeroControl draw theirs with it, and so does a plugin's
// knob that is attached its own way (comp1's, under Comp Follow), so the suite's names never drift.
struct KnobName
{
    enum class Size
    {
        small,
        hero
    };
    juce::String name;
    bool live = true;
    Size size = Size::small;
    // The refined look's name (Knob::Look::refined): UPPERCASE, bold and tracked, in colour::refinedLabel, and text1
    // while its knob is lit (hovered or dragged).
    bool refined = false;
    bool lit = false;
};
// Draws name centred at the top of area.
void paintKnobName (juce::Graphics& g, const KnobName& name, juce::Rectangle<int> area);

// A small knob on one host parameter: the knob with its arc in its accent colour (curveMain unless set) and its name
// under it, dimmed while off() says so (a filter switched off). The knob is named and titled with the parameter's
// name, as a screen reader and a test find it. Its Knob Readout reads as valueText(): "Off" while off() says so, else
// text() where set, else reading() of the parameter's plain value, else the parameter's own text. The hint, what it
// does, is its help (staple::setHelp), which the help strip shows.
class LabelledKnob final : public juce::Component
{
public:
    using Reading = std::function<juce::String (double plain)>;

    LabelledKnob (juce::RangedAudioParameter& parameter, const juce::String& label, float diameter, Reading reading = {},
                  const juce::String& hint = {});

    // Move the dial to a different parameter without changing the visible control or Tab order.
    void retarget (juce::RangedAudioParameter& next, Reading format = {});
    Knob& knob() { return dial; }
    juce::String labelText() const { return label; }
    juce::String valueText() const;
    juce::String hintText() const { return hint; }
    void setHint (const juce::String& text);
    void setAccent (juce::Colour colour);
    // The knob's look (Knob::Look), and its name's with it; a glyph in the face where given (refined only).
    void setLook (Knob::Look look, std::optional<Icon> glyph = std::nullopt);
    // While it says so, the value reads "Off" and the name is dimmed.
    std::function<bool()> off;
    // In place of the parameter's own reading, where set.
    std::function<juce::String()> text;

    void resized() override;
    void paint (juce::Graphics& g) override;

    static constexpr int labelHeight = 16, gap = 4;
    // Centre the face on a shared axis and the caption on a shared line, even
    // when a neighbour reserves more space for a second parameter's ring.
    void alignInColumn (juce::Rectangle<int> column, int faceCentreY, int labelY);
    // Reserve room for an outer arc's end marks above the name.
    void setLabelGap (int pixels)
    {
        labelGap = juce::jmax (0, pixels);
        resized();
        repaint();
    }
    int idealHeight() const { return labelTop() + labelHeight; }
    // Where the name's line starts, from the top.
    int labelTop() const { return dial.getIdealSize() + labelGap; }

private:
    juce::RangedAudioParameter* parameter;
    Knob dial;
    std::optional<juce::SliderParameterAttachment> attachment;
    juce::String label, hint;
    Reading reading;
    juce::Colour accent;
    // Where the name is drawn: the Knob Readout covers it from its top, as eq1's Readout covers its knobs' labels.
    int labelGap = gap;
    juce::Component nameSpot;
};

} // namespace staple
