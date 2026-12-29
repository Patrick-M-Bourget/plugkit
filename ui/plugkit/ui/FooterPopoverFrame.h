#pragma once

#include "EditorTick.h"
#include "FooterReadout.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/Popover.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

namespace plugkit::ui
{

// One of a footer popover's toggles (eq1's Phase Invert and Auto Gain): an icon, or a letter (Auto
// Gain's "A"), sharing the icon toggle surface. A click toggles it; it never takes focus from a click.
class OutputToggle final : public juce::Button
{
public:
    OutputToggle (const juce::String& title, std::optional<staple::Icon> icon, const juce::String& letter = {});
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    void buttonStateChanged() override { surface.stateChanged(); }
    staple::IconSurface surface { *this };
    std::optional<staple::Icon> icon;
};

// The frame of a popover a footer readout (FooterReadout) opens, the Output readout's output popover among them: a
// staple::Popover that opens above the readout, aligned to its outside edge, and closes on Escape or a click outside it and the readout. While open it
// follows the processor on the editor's tick (EditorTick), and it shows the processor's state again as it opens,
// through followProcessor. A plugin's popover derives from it: it adds its controls, sizes its card (setCardSize),
// lays them out, and gives followProcessor, which it also calls once its controls are built. The footer opens and
// closes it from the readout's click, and puts it back in the footer, hidden, in onClose, as eq1's does: attachTo
// wires both.
class FooterPopoverFrame : public staple::Popover, private EditorTick::Client
{
public:
    explicit FooterPopoverFrame (bool right = true);
    ~FooterPopoverFrame() override;

    // Opens above the readout, aligned to its outside edge, kept inside the overlay layer, once it shows the processor's state.
    void openFrom (juce::Component& readout);

    // Wires it to the footer readout that opens it, as eq1's footer wires its Output readout: a click on readout opens
    // it (the readout fill2 while it is open) or closes it, and once closed it goes back into footer, hidden, where it
    // waits from now on. Sets readout's onClick and its own onClose, which refer to all three, so the footer holds the
    // readout and the popover.
    void attachTo (FooterReadout& readout, juce::Component& footer);

protected:
    // Refresh channel availability and other processor state on open and while visible.
    virtual void followProcessor() = 0;

private:
    void tick (double seconds) override;
    const bool alignRight;
};

} // namespace plugkit::ui
