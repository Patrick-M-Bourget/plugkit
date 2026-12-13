#pragma once

// New in plugkit (limiter1's Full and Compact views, after FabFilter Pro-L 2; Pat, Dec 13: "bottom bar not in the header").

#include "EditorTick.h"
#include "Session.h"
#include "staple/controls/SegmentedSwitch.h"

#include <functional>

namespace plugkit::ui
{

// The footer's Full | Compact switch, for a plugin that offers a Compact view (Session::offersCompactView): two
// segments, the shown view lit. A pick is the session's view (Session::setView), as a pick in the UI Scale menu's View
// section is, and both follow the session on the editor's tick, so a restored session or the other one's pick shows
// here. It sits in the footer at the same place in every plugin that has one: at the right, before the UI Scale menu.
// Not a parameter and not undoable: the view is saved with the session, not in Presets.
class ViewSwitch final : public juce::Component, private EditorTick::Client
{
public:
    explicit ViewSwitch (Session& session);

    Session::View shownView() const { return segments.chosen() == 1 ? Session::View::compact : Session::View::full; }
    // The switch itself: segment (0) is Full, segment (1) Compact.
    staple::SegmentedSwitch& switcher() { return segments; }
    int idealWidth() const { return segments.idealWidth(); }
    void resized() override { segments.setBounds (getLocalBounds()); }
    // After a pick, for the editor to resize itself (EditorShell::applyUiScale), as UiScaleMenu::onPicked.
    std::function<void()> onPicked;

private:
    void tick (double seconds) override;

    Session& session;
    staple::SegmentedSwitch segments;
};

} // namespace plugkit::ui
