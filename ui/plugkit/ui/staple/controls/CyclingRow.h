#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{
// Extracted from eq1's AnalyzerRow. Add choices in descending order. Click, Space or Return
// advances to the previous entry and wraps. Override nextIndex for non-uniform steps.
class CyclingRow : public juce::ComboBox
{
public:
    CyclingRow (const juce::String& title, const juce::String& label);

    // Moves it to its next value, as a click does.
    void cycle();

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent&) override {}
    void mouseUp (const juce::MouseEvent&) override {}
    bool keyPressed (const juce::KeyPress& key) override;
    void showPopup() override { cycle(); }

protected:
    // The item index a click moves to; by default the previous one (the next larger value), wrapping.
    virtual int nextIndex() const;

private:
    juce::String label;
};

} // namespace staple
