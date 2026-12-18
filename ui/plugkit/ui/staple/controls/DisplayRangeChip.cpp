// Copied from eq1's plugin/DisplayRangeChip.cpp (eq1 at 9f171ae), in namespace staple, reading and setting the Display
// Range through its owner; listed in eq1#231.

#include "DisplayRangeChip.h"

#include "../../ShowMenu.h"
#include "../../ValueText.h"

namespace staple
{

namespace
{
// The menu's width and rows (HANDOFF.md, the Display Range listbox).
constexpr int menuWidth = 93, menuRowHeight = 26;
} // namespace

juce::String DisplayRangeChip::rangeText (int rangeDb)
{
    // Plus or minus the range, in whole dB (ValueText's dB with no sign of its own).
    return juce::String::charToString (0x00B1) + plugkit::ui::valueText::signedDb (rangeDb, { .decimals = 0, .plus = false });
}

DisplayRangeChip::DisplayRangeChip (std::function<int()> get, std::function<void (int)> set)
    : TextChip (rangeText (get()), Look::filled, tokens::size::fs2), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      rangeDb (std::move (get)), setRangeDb (std::move (set))
{
    setName ("Display Range");
    setTitle ("Display Range");
    setChevron (true);
    setTextIsValue (true);
}

juce::PopupMenu DisplayRangeChip::menu()
{
    juce::PopupMenu popup;
    const juce::Component::SafePointer<DisplayRangeChip> chip (this);
    for (int range : plugkit::ui::display::displayRanges)
    {
        juce::PopupMenu::Item item (rangeText (range));
        item.setTicked (range == rangeDb());
        item.setAction ([chip, range] {
            if (chip == nullptr)
                return;
            chip->setRangeDb (range);
            chip->follow();
        });
        popup.addItem (std::move (item));
    }
    return popup;
}

void DisplayRangeChip::clicked()
{
    plugkit::ui::showChoiceMenu (menu(), *this,
                           juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (menuWidth).withStandardItemHeight (menuRowHeight));
}

void DisplayRangeChip::follow()
{
    const auto shown = rangeText (rangeDb());
    if (shown == getButtonText())
        return;
    setButtonText (shown);
    // Its width follows its text; it keeps its right edge.
    if (! getBounds().isEmpty())
        setBounds (getBounds().withLeft (getRight() - getIdealWidth()));
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
}

} // namespace staple
