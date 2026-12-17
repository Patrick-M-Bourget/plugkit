#pragma once

#include "EditorTick.h"
#include "Session.h"
#include "staple/controls/IconButton.h"

namespace plugkit::ui
{
// One focus target in the footer. The glyph and accessible action describe
// the destination. Session restore and the scale menu can also change it.
class ViewSwitch final : public staple::IconButton, private EditorTick::Client
{
public:
    explicit ViewSwitch (Session& session);
    Session::View shownView() const { return shown; }
    int idealWidth() const { return staple::tokens::footer::itemHeight; }
    std::function<void()> onPicked;

private:
    void tick (double seconds) override;
    Session& session;
    Session::View shown;
};
} // namespace plugkit::ui
