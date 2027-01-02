#pragma once

// New in plugkit, lifted from eq1's plugin/FooterBar.h (eq1 at dbb1127): its OutputReadout's look and behaviour, with
// isOpen, as a readout any setting in the footer can use; listed in eq1#231. Its drag, keys and double-click are
// eq1's OutputReadout's at eq1 df4ea6f (eq1#242), made available to any readout through makeDraggable.

#include "KeyboardSlider.h"
#include "staple/controls/TextChip.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui
{

// The footer's Gain Scale readout: its value as text ("100%"). A vertical drag moves
// it 1% per pixel (0.25% with Shift) in whole percent, as one gesture; the up and down keys step it by
// 5% (1% with Shift); a double-click sets 100%, as one gesture.
class GainScaleReadout final : public KeyboardSlider
{
public:
    GainScaleReadout();
    int getIdealWidth() const;

    // Drawn in text4 while Global Bypass leaves it unapplied.
    void setNotApplied (bool notApplied);
    bool isNotApplied() const { return notApplied; }
    // What it shows: "100%".
    juce::String text() const;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

private:
    double valueDraggedBy (double from, float pixels, bool fine) override;
    bool notApplied = false;
};

// A footer readout: a setting's value as text the plugin sets on its editor's tick ("SAT +6.0 dB"), in text1. Given
// less than its full width (getIdealWidth), it shows only its short label ("SAT"), clipped if it has less room even
// than that; it is never hidden. A click opens and closes its popover (FooterPopoverFrame), which the plugin's footer
// wires to it; fill2 behind it while that is open. A screen reader reads it as a button titled by its setting whose
// value is its whole text, shrunk or not. The Output readout (OutputReadout) is one.
//
// Made draggable (makeDraggable), it also moves its setting: a vertical drag moves it as a Knob does (the whole range
// over 200 px, 800 px with Shift), as one gesture; the up and down keys step it as a Knob's do; a double-click sets
// its double-click return value (its attachment's default), as one gesture, preserving the popover state
// from before the first press. A click without a drag, or Return, still opens and closes its popover. The value moves through
// setting(), which the plugin attaches to the setting's parameter: a KeyboardSlider that is never shown, whose drags
// and keys the readout passes on.
class FooterReadout : public staple::TextChip
{
public:
    // Titled by its setting ("Saturation"), with the short label it shrinks to ("SAT") and a help line saying what it
    // reads and that a click opens its popover.
    FooterReadout (const juce::String& title, const juce::String& label, const juce::String& helpText);

    // The width it needs to show its label: the least a footer gives it.
    void setShortLabel (const juce::String& text)
    {
        if (label != text) { label = text; repaint(); }
    }
    int getShrunkWidth() const { return idealWidthFor (label); }
    // Whether it has less than its full width, so shows only its label.
    bool isShrunk() const { return getWidth() < getIdealWidth(); }

    // Drawn in text4 while its setting is not applied (Global Bypass on, for Output).
    void setNotApplied (bool notApplied);
    bool isNotApplied() const { return notApplied; }
    // Whether its popover is open.
    void setOpen (bool open);
    bool isOpen() const { return open; }

    // Lets a drag, the up and down keys and a double-click move its setting, settingName ("Output Gain"), through
    // setting(); helpText replaces the previous help line.
    void makeDraggable (const juce::String& settingName, const juce::String& helpText);
    bool isDraggable() const { return draggable; }
    // The hidden slider a drag moves, for the plugin to attach to the setting's parameter.
    KeyboardSlider& setting() { return slider; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress& key) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType cause) override;

protected:
    juce::String shownText() const override { return isShrunk() ? label : getButtonText(); }

private:
    class Setting final : public KeyboardSlider
    {
    public:
        using KeyboardSlider::continueMouseDrag;
        using KeyboardSlider::endMouseDrag;
        using KeyboardSlider::isMouseDragging;
        using KeyboardSlider::startMouseDrag;

    private:
        double valueDraggedBy (double from, float pixels, bool fine) override;
    };

    juce::String label;
    Setting slider;
    std::optional<bool> openBeforeClick;
    bool notApplied = false, open = false, draggable = false;
};

} // namespace plugkit::ui
