#pragma once

// Copied from eq1's plugin/staple/controls/TextChip.h (eq1 at dbb1127); listed in eq1#231.

#include "../Fonts.h"
#include "../Icons.h"
#include "../Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace staple
{

// Staple's text button (HANDOFF.md §1.2). Filled: fill1 with r2 corners, its text in fs2 or fs3 at 500,
// with an optional chevron after it (the Display Range chip's 8 px dropdown, the Analyzer button's
// 10 px dropdown). Plain: text only, with a fill1 box on hover (A/B Compare, Copy, the footer readouts, the
// Preset browser's actions). Numbers keep their width (Manrope's tabular figures). Hover lights it
// (staple::lit); disabled, it dims to 35 %. A screen reader reads it as a button by its title, or,
// for a chip whose text is a value (setTextIsValue), reads that text as its value.
class TextChip : public juce::Button
{
public:
    enum class Look
    {
        filled,
        plain
    };

    // A chevron after the text: its icon, its side in px, the gap before it and its alpha over the ink.
    struct Chevron
    {
        Icon icon = Icon::dropdown;
        float size = 8.0f, gap = 5.0f, alpha = 0.55f;
        bool expanded = false;
    };

    // Menu placement follows available space. The indicator always points down.
    static Chevron footerChevron (float gap, bool expanded = false)
    {
        return { Icon::dropdown, 10.0f, gap, 0.6f, expanded };
    }

    TextChip (const juce::String& text, Look look, float fontSize = tokens::size::fs3, Weight weight = Weight::medium);

    // Footer dropdowns share the row's background. Elsewhere the same selector
    // retains its normal filled surface, including inside floating panels.
    static void markFooter (juce::Component& footer);

    // Shows the default chevron, the Display Range chip's, or none.
    void setChevron (bool shown);
    void setChevron (Chevron look);
    // The space either side of its text (by default 8 px filled, 6 px plain).
    void setPadding (float left, float right);
    // Where its text sits between its padding: centred by default, or to the left with a chevron.
    // To the right, its text ends in one place whichever label it shows.
    void setTextJustification (juce::Justification j);
    // Whether its text is a value a screen reader reads (the Display Range chip's "±12 dB"), rather
    // than an action's name (Copy).
    void setTextIsValue (bool isValue) { textIsValue = isValue; }
    // Its text in this colour whatever its state (the footer readouts' text1, or text4 while not
    // applied), rather than text2 lit to text1.
    void setInk (std::optional<juce::Colour> colour);
    // Its text, padding and chevron.
    int getIdealWidth() const;
    // The width it needs for the widest of texts, so it keeps one width whichever of them it shows (a choice chip's
    // choices).
    int widestIdealWidth (const juce::StringArray& texts) const;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

protected:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    juce::Font textFont() const;
    // The width it needs to show this text, with its padding and chevron.
    int idealWidthFor (const juce::String& text) const;
    // The text it paints: its button text, unless a chip shows something shorter in its place (a footer readout's label).
    virtual juce::String shownText() const { return getButtonText(); }

private:

    Look look;
    float fontSize;
    Weight weight;
    float paddingLeft, paddingRight;
    std::optional<Chevron> chevron;
    std::optional<juce::Justification> justification;
    bool textIsValue = false;
    std::optional<juce::Colour> fixedInk;
};

} // namespace staple
