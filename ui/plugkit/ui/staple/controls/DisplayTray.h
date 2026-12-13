#pragma once

// New in plugkit (limiter1's advanced tray, after FabFilter Pro-L 2's; spec "limiter1 UI spec", Dec 13): eq1's floating
// slide-out panel (SlideOutPanel) docked at a display's bottom-left, holding the controls you tune now and then.

#include "Tween.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace staple
{

// A display's tray: closed, a small « tab at the display's bottom-left; open, a floating card slides out from the left
// over the display's foot, in eq1's floating shape (a raised card with a soft shadow, no outline), the caller's
// content on it (usually ControlGroups) and » at its top right, in its own margin, to close it. It slides and fades over motion::dur3Ms.
//
// The caller sets the tray's bounds to the display (boundsIn gives the corner it takes), says what goes on it
// (setContent), and keeps whether it is open with the session, not in a Preset or an undo step: onToggled reports a
// click on the tab or the », and setOpen shows a state without calling it. Clicks outside the tab and the card go
// through to the display under it.
class DisplayTray final : public juce::Component
{
public:
    explicit DisplayTray (const juce::String& name);
    ~DisplayTray() override;

    // The card's content, which the caller owns, and the size it takes on the card (inside the padding).
    void setContent (juce::Component* content, juce::Point<int> size);
    juce::Component* content() const { return held; }

    void setOpen (bool open, bool animate);
    bool isOpen() const { return slide.target() > 0.0f; }
    // How far out the card is: 0 closed, 1 open.
    float openness() const { return slide.value(); }
    // A click on the tab or the » (true: opened).
    std::function<void (bool)> onToggled;

    juce::Button& openTab();
    juce::Button& closeTab();

    // Laid out, in the tray's own coordinates: the card at its full extent (as open), where it is drawn now, and the tab.
    juce::Rectangle<int> cardArea() const;
    juce::Rectangle<int> shownCardArea() const;
    juce::Rectangle<int> tabArea() const;
    // The card's size for content of size, with its padding.
    static juce::Point<int> cardSize (juce::Point<int> contentSize);

    static constexpr int margin = 10, paddingX = 18, paddingRight = 34, paddingTop = 14, paddingBottom = 12, tabWidth = 28, tabHeight = 24, closerSize = 22;

    bool hitTest (int x, int y) override;
    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    class Tab;
    void layOut();

    std::unique_ptr<Tab> tab, closer;
    juce::Component* held = nullptr;
    juce::Point<int> contentSize;
    Tween slide;
};

} // namespace staple
