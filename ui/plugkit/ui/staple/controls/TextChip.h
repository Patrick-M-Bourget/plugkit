#pragma once

// Copied from eq1's plugin/staple/controls/TextChip.h (eq1 at dbb1127); listed in eq1#231.

#include "../Fonts.h"
#include "../Icons.h"
#include "../Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace staple
{

// Dropdowns keep their hit bounds and show a surface only during interaction.
// Shared with native ComboBoxes. The caller draws the label and down chevron.
void paintSelectorSurface (juce::Graphics&, const juce::Component&, juce::Rectangle<float>, bool hovered, bool active);

// Non-selector buttons retain the filled and plain treatments. Numbers use
// tabular figures and accessibility handlers expose the action or its value.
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

    // Mark the footer for controls such as PillButton that adapt to its layout.
    static void markFooter (juce::Component& footer);

    // Shows the default chevron, the Display Range chip's, or none.
    void setChevron (bool shown);
    void setChevron (Chevron look);
    // Paint a setting name within the button. A shared column aligns vertical forms.
    void setInlineLabel (juce::String label, int column = 0);
    const juce::String& getInlineLabel() const { return inlineLabel; }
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
    void setMenuOpen (bool open);
    bool isExpanded() const { return chevron && (chevron->expanded || menuOpen); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    juce::Font textFont() const;
    // The width it needs to show this text, with its padding and chevron.
    int idealWidthFor (const juce::String& text) const;
    // The text it paints: its button text, unless a chip shows something shorter in its place (a footer readout's label).
    virtual juce::String shownText() const { return getButtonText(); }

private:

    juce::String inlineLabel;
    int labelSpace = 0;
    // Keep the spaces inside an item smaller than the space between items.
    float innerGap (float normal) const { return paddingRight <= 2.0f ? std::min (normal, 4.0f) : normal; }
    float labelExtent() const { return labelSpace > 0 ? static_cast<float> (labelSpace) + innerGap (tokens::footer::labelGap) : 0.0f; }
    Look look;
    float fontSize;
    Weight weight;
    float paddingLeft, paddingRight;
    std::optional<Chevron> chevron;
    std::optional<juce::Justification> justification;
    bool menuOpen = false;
    bool textIsValue = false;
    std::optional<juce::Colour> fixedInk;
};

} // namespace staple
