#include "MenuChip.h"

#include "../../ShowMenu.h"

namespace staple
{

namespace
{
// The menu's rows, as the Display Range chip's.
constexpr int menuRowHeight = 26;
} // namespace

MenuChip::MenuChip (const juce::String& title, juce::StringArray names, std::function<int()> get, std::function<void (int)> set,
                    const juce::String& textPrefix)
    : TextChip (textPrefix + names[get()], Look::filled, tokens::size::fs2), plugkit::ui::EditorTick::Client (static_cast<juce::Component&> (*this)),
      choices (std::move (names)), current (std::move (get)), pick (std::move (set)), prefix (textPrefix)
{
    setName (title);
    setTitle (title);
    setChevron (true);
    setTextIsValue (true);
}

juce::PopupMenu MenuChip::menu()
{
    juce::PopupMenu popup;
    const juce::Component::SafePointer<MenuChip> chip (this);
    for (int i = 0; i < choices.size(); ++i)
    {
        juce::PopupMenu::Item item (choices[i]);
        item.setTicked (i == current());
        item.setAction ([chip, i] {
            if (chip != nullptr)
                chip->choose (i);
        });
        popup.addItem (std::move (item));
    }
    return popup;
}

void MenuChip::choose (int index)
{
    if (index < 0 || index >= choices.size())
        return;
    pick (index);
    follow();
}

void MenuChip::clicked()
{
    plugkit::ui::showChoiceMenu (menu(), *this, juce::PopupMenu::Options().withTargetComponent (this).withStandardItemHeight (menuRowHeight));
}

void MenuChip::follow()
{
    const auto shown = textFor (current());
    if (shown == getButtonText())
        return;
    setButtonText (shown);
    if (! getBounds().isEmpty())
        setBounds (getBounds().withLeft (getRight() - getIdealWidth()));
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
}

} // namespace staple
