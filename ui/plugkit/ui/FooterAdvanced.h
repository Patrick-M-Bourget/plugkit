#pragma once

// Legacy footer toggle. New editors use rings and section-specific drawers.

#include "staple/controls/TextChip.h"
#include "staple/Tokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace plugkit::ui
{

// The footer's Advanced toggle: "Advanced" as a plain footer text button, as quiet as eq1's footer label (text2, lit to
// text1 on hover), with a down chevron after it in either state.
// Open, its text is text1 on fill2, as a footer readout is while its popover is open. A footer lays it out first
// in its right-hand group, before the readouts. A click, Space or Return toggles it; it is an editor's view state,
// not a parameter, so it takes no undo step. A screen reader reads it as a toggle button titled "Advanced controls".
class FooterAdvanced final : public staple::TextChip
{
public:
    FooterAdvanced();

    // Shows the toggle open or closed without calling onToggle (an editor showing its saved view).
    void setOpen (bool open);
    bool isOpen() const { return getToggleState(); }

    // After a click, Space or Return opens or closes it.
    std::function<void (bool open)> onToggle;

    static constexpr int height = staple::tokens::footer::itemHeight;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    void showState();
};

} // namespace plugkit::ui
