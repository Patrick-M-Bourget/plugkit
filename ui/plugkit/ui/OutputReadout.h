#pragma once

// New in plugkit, lifted from eq1's plugin/FooterBar.h (eq1 at dbb1127): its OutputReadout, as a FooterReadout, and
// outputReadoutText, taking Output Gain's silent bottom, where eq1's reads its own parameter's; listed in eq1#231.

#include "FooterReadout.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <limits>

namespace plugkit::ui
{

// What the Output readout shows: a level in dB to one decimal, signed ("+0.0 dB", "−1.8 dB"), or "−inf dB" at or
// below silentDb, Output Gain's silent bottom (eq1's -80 dB), or for a level that isn't finite. A range with no
// silent bottom (comp1's) leaves silentDb out.
juce::String outputReadoutText (double db, double silentDb = -std::numeric_limits<double>::infinity());

// Both footer readouts show the editable trim. Auto Gain is reported separately in help.
// The Output popover is
// the plugin's output popover. It is not applied while Global Bypass is on.
//
// makeDraggable lets a drag, the up and down keys and a double-click (0 dB) move Output Gain, as eq1's does (eq1#242):
// the plugin then attaches outputGain() to its Output Gain parameter.
class OutputReadout final : public FooterReadout
{
public:
    explicit OutputReadout (bool input = false);
    void showDirection() { setInlineLabel (isInput ? "In" : "Out"); }

    // Allow two signed digits and the silent bottom without moving neighbouring controls.
    int preferredWidth() const;
    void setMonitorActive (bool active);
    bool hasMonitorSlot() const { return monitorSlot; }
    bool monitorActive() const { return monitoring; }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    // Draggable as Output Gain, with a help line saying so (FooterReadout::makeDraggable).
    void makeDraggable();
    KeyboardSlider& outputGain() { return setting(); }

private:
    bool isInput, monitoring = false, monitorSlot = false;

};

} // namespace plugkit::ui
