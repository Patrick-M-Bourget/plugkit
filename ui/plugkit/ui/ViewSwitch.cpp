// New in plugkit: the footer's Full | Compact switch (ViewSwitch.h).

#include "ViewSwitch.h"

#include "staple/Help.h"

namespace plugkit::ui
{

ViewSwitch::ViewSwitch (Session& s)
    : EditorTick::Client (static_cast<juce::Component&> (*this)),
      session (s),
      segments ("View", { "Full", "Compact" }, [this] (int index) {
          session.setView (index == 1 ? Session::View::compact : Session::View::full);
          if (onPicked != nullptr)
              onPicked();
      })
{
    setTitle ("View");
    addAndMakeVisible (segments);
    staple::setHelp (segments, "Full shows the waveform and every meter; Compact keeps the main controls and meters in a smaller window.");
    segments.setChosen (session.view() == Session::View::compact ? 1 : 0);
}

void ViewSwitch::tick (double)
{
    const int now = session.view() == Session::View::compact ? 1 : 0;
    if (now != segments.chosen())
        segments.setChosen (now);
}

} // namespace plugkit::ui
