// New in plugkit, lifted from eq1's plugin/FooterBar.cpp (eq1 at dbb1127): its UiScaleMenu, taking the Session.

#include "UiScaleMenu.h"
#include "staple/Help.h"

#include "Accessibility.h"
#include "Session.h"
#include "ShowMenu.h"
#include "UiScale.h"
#include "ValueText.h"

namespace plugkit::ui
{

UiScaleMenu::UiScaleMenu (Session& s)
    : staple::IconButton ("UI Scale", staple::Icon::uiScale), EditorTick::Client (static_cast<juce::Component&> (*this)), session (s)
{
    setTitle ("UI Scale");
    setTooltip (session.offersCompactView() ? "UI Scale and view" : "UI Scale");
    setIconSize (14.0f);
    staple::setHelp (*this, session.offersCompactView() ? "Resize the interface or switch between Full and Compact."
                                                        : "Resize the interface without changing the sound.",
                     "UI Scale");
    shown = session.uiScalePercent();
    shownCompact = session.view() == Session::View::compact;
    onClick = [this] {
        showMenu (menu(), *this, juce::PopupMenu::Options().withTargetComponent (this).withInitiallySelectedItem (shown), [safe = juce::Component::SafePointer<UiScaleMenu> (this)] (int picked) {
            if (safe != nullptr && picked > 0)
                safe->pick (picked);
        });
    };
}

juce::PopupMenu UiScaleMenu::menu() const
{
    juce::PopupMenu items;
    items.addSectionHeader ("UI Scale");
    for (int percent : uiScale::percents)
        items.addItem (percent, valueText::percent (percent), true, percent == shown);
    if (session.offersCompactView())
    {
        items.addSectionHeader ("View");
        items.addItem (fullViewItem, "Full", true, ! shownCompact);
        items.addItem (compactViewItem, "Compact", true, shownCompact);
    }
    return items;
}

void UiScaleMenu::pick (int item)
{
    if (item == fullViewItem || item == compactViewItem)
    {
        pickView (item == compactViewItem ? Session::View::compact : Session::View::full);
        return;
    }
    session.pickUiScale (item);
    shown = session.uiScalePercent();
    if (onPicked != nullptr)
        onPicked (shown);
}

void UiScaleMenu::pickView (Session::View view)
{
    session.setView (view);
    shownCompact = session.view() == Session::View::compact;
    if (onPicked != nullptr)
        onPicked (shown);
}

void UiScaleMenu::tick (double)
{
    shown = session.uiScalePercent();
    shownCompact = session.view() == Session::View::compact;
}

std::unique_ptr<juce::AccessibilityHandler> UiScaleMenu::createAccessibilityHandler()
{
    return accessibility::handler (*this, juce::AccessibilityRole::button, [this] { return valueText::percent (shown) + (shownCompact ? ", Compact" : ""); }, [this] { triggerClick(); });
}

} // namespace plugkit::ui
