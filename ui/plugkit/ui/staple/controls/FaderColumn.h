#pragma once

// New in plugkit, for limiter1 (Pat, 2026-12-13: FabFilter Pro-L 2's layout, "it's UI is quite strong"): a plugin's
// one main control as a tall fader at its display's edge, with a pill at its foot that opens a tray of the others.

#include "PillButton.h"
#include "SlideOutPanel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace staple
{

// The Full view's edge column (plugkit's design-system README, "The edge fader and its tray"): one main control as a
// tall ThresholdFader running down the display's left edge, its value over it in the Readout's font and its name under
// it as a hero's is named (paintKnobName), the level it is set against beside its thumb (ThresholdFader::readLevel).
// At its foot, when the plugin has a tray, a compact pill (limiter1's "Limiter") lit while the tray is open: the floating
// slab with the plugin's other main controls, which the plugin shows and hides (onTrayToggled). The plugin attaches the
// fader (ThresholdAttachment) and lays the column out width wide, as tall as the display.
//
// The control's hint is its help (setHelp), which the help strip shows over any of it.
class FaderColumn final : public juce::Component, private juce::Slider::Listener
{
public:
    FaderColumn (const juce::String& name, const juce::String& hint, double lowDb, double topDb);
    ~FaderColumn() override;

    ThresholdFader& fader() { return slider; }
    juce::String name() const { return title; }
    // The value as it reads over the fader: the fader's own text (textFromValueFunction).
    juce::String valueText();

    // Gives it the tray's pill, named text; the plugin opens and closes its tray from onTrayToggled.
    void setTray (const juce::String& text);
    bool hasTray() const { return tray != nullptr; }
    PillButton* trayButton() { return tray.get(); }
    // Shows the tray open or closed (a restored view), without calling onTrayToggled.
    void setTrayOpen (bool open);
    bool isTrayOpen() const { return tray != nullptr && tray->getToggleState(); }
    std::function<void (bool open)> onTrayToggled;

    // Rides the value on a tag beside the thumb, at the fader's right, in place of the line over it (Pro-L 2's Gain, Pat
    // 2026-12-13): the fader moves to the column's left to give the tag room, and the tag follows the thumb as it moves.
    void setValueRides (bool rides);
    bool valueRides() const { return riding; }
    // The riding tag's box, in the column's coordinates.
    juce::Rectangle<float> tagArea();
    static constexpr float tagHeight = 18.0f, tagGap = 4.0f;

    // The column's width, and its rows: the value's line, the gap round the fader, the name's line and the pill's.
    static constexpr int width = 84, valueHeight = 18, gap = 6, nameHeight = 18, trayHeight = PillButton::compactHeight, trayGap = 12;
    static constexpr int faderWidth = 30;
    juce::Rectangle<int> valueArea() const;
    juce::Rectangle<int> nameArea() const;

    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }

    ThresholdFader slider;
    std::unique_ptr<PillButton> tray;
    juce::String title;
    bool riding = false;
};

} // namespace staple
