#pragma once

// New in plugkit, lifted from comp1's plugin/MeterLabel.h (comp1 at 754016a), in namespace plugkit::ui.

#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui
{

// A meter's label, one line under its bar, for the Gain Reduction meters and the Output Meter alike: its text in
// uppercase, in the kit's label style (staple::labelFont, its 14 px line) in text3, letter-spaced as uppercase text is,
// centred. Named by its text, as a test finds it. The meter it labels is already read by its own title, so a screen
// reader skips it.
class MeterLabel final : public juce::Component
{
public:
    explicit MeterLabel (const juce::String& text);

    // The meter and caption share a parent. Keep the caption outside the meter hit target.
    void place (juce::Component& meter, juce::Rectangle<int> column)
    {
        setBounds (column.removeFromBottom (lineHeight));
        meter.setBounds (column);
    }

    void setText (const juce::String& text)
    {
        const auto next = text.toUpperCase();
        if (getName() == next) return;
        setName (next);
        repaint();
    }

    // The output meter follows the signal heard during a momentary audition.
    void setKeyListen (juce::Component& meter, bool active)
    {
        setText (active ? "KEY" : "OUT");
        meter.setTitle (active ? "Key Listen Output Meter" : "Output Meter");
    }

    void paint (juce::Graphics& g) override;

    // The width its text takes, rounded up to whole pixels.
    int textWidth() const;

    static constexpr int lineHeight = 14;
};

} // namespace plugkit::ui
