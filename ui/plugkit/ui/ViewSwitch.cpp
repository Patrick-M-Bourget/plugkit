#include "ViewSwitch.h"
#include "staple/Help.h"

namespace plugkit::ui
{
ViewSwitch::ViewSwitch (Session& s)
    : staple::IconButton ("View", staple::Icon::compactView),
      EditorTick::Client (static_cast<juce::Component&> (*this)),
      session (s), shown (s.view() == Session::View::full ? Session::View::compact : Session::View::full)
{
    setIconSize (15.0f);
    setWantsKeyboardFocus (true);
    tick (0);
    onClick = [this] {
        session.setView (session.view() == Session::View::full ? Session::View::compact : Session::View::full);
        tick (0);
        if (onPicked) onPicked();
    };
}

void ViewSwitch::tick (double)
{
    if (shown == session.view()) return;
    shown = session.view();
    const bool compact = shown == Session::View::compact;
    const juce::String action = compact ? "Switch to Full view" : "Switch to Compact view";
    setIcon (compact ? staple::Icon::fullView : staple::Icon::compactView);
    setTitle (action);
    setTooltip (action);
    staple::setHelp (*this, compact ? "Show the full editor and its detailed controls." : "Keep the main controls and meters in a smaller view.", action);
}
} // namespace plugkit::ui
