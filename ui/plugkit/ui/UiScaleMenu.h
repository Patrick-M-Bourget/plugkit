#pragma once

// New in plugkit, lifted from eq1's plugin/FooterBar.h (eq1 at dbb1127): its UiScaleMenu, taking the Session, which a
// pick sets and whose UI Scale it shows on the editor's tick, where eq1's FooterBar tells it what to show.

#include "EditorTick.h"
#include "Session.h"
#include "staple/controls/IconButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace plugkit::ui
{

// The footer's UI Scale menu: an icon that opens a menu titled "UI Scale" of the five UI Scales, the
// current one ticked. A pick is the session's UI Scale (Session::pickUiScale), and the default for new instances.
//
// For a plugin that offers a Compact view (Session::View), the menu then has a "View" section of Full and Compact, the
// current one ticked, as FabFilter Pro-L 2's Resize menu has: a pick is the session's view (Session::setView). The one
// place every plugin switches its view, so a user who has done it in one knows where it is in the others.
class UiScaleMenu final : public staple::IconButton, private EditorTick::Client
{
public:
    explicit UiScaleMenu (Session& session);

    // The View section's items' IDs, apart from the UI Scales' (their percents).
    static constexpr int fullViewItem = 1, compactViewItem = 2;

    juce::PopupMenu menu() const;
    // As a pick in the menu, of a UI Scale's percent or a view's item: sets and shows it, and reports it.
    void pick (int item);
    void pickView (Session::View view);
    int shownPercent() const { return shown; }
    bool showsCompactView() const { return shownCompact; }

    // After a pick of a UI Scale or a view, with the UI Scale, for the editor to size itself (EditorShell::applyUiScale).
    std::function<void (int)> onPicked;

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    // Follows the session's UI Scale and view, which a restored session changes too.
    void tick (double seconds) override;

    Session& session;
    int shown = 100;
    bool shownCompact = false;
};

} // namespace plugkit::ui
