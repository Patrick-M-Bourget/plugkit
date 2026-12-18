#pragma once

// Copied from eq1's plugin/staple/controls/Popover.h (eq1 at dbb1127); listed in eq1#231.

#include "Tween.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace staple
{

// Staple's popover (HANDOFF.md §4 "Menus / popovers / cards"): a card on menu with a 1 px line2 edge,
// r3 corners and shadow1, opened beside the component that opens it, inside that component's overlay
// layer (Overlay.h), popping in over dur2 from 3 px lower at 98.5 % scale. Opened from the keyboard,
// focus moves into it; opened by a click, focus stays where it was. A click anywhere outside it and its
// opener, or Esc, closes it, and focus inside it goes back to the opener. A click in a modal window in
// front of it (a popup menu opened from a control inside it, which is a window of its own) isn't outside
// it. Its contents (the children a caller adds, laid out in getCardBounds()) are in the focus order only
// while it is open; its own chrome is never a focus stop.
class Popover : public juce::Component, private juce::KeyListener
{
public:
    enum class Placement
    {
        below,
        above
    };

    Popover();
    ~Popover() override;

    // The card's size; the component is larger by the shadow's margins.
    void setCardSize (int width, int height);
    juce::Rectangle<int> getCardBounds() const;

    // Opens beside opener, on the preferred side if there is room there, else on the other.
    void open (juce::Component& opener, Placement preferred = Placement::below);
    void close();
    bool isOpen() const { return opener != nullptr; }

    std::function<void()> onClose;

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    bool keyPressed (const juce::KeyPress& key) override;
    // Every press in the app, as a global mouse listener, while it is open.
    void mouseDown (const juce::MouseEvent& event) override;
    void moved() override;

protected:
    // Re-anchor a visible card after its opener or the editor changes size.
    void positionAtOpener (Placement preferred, bool alignRight);

private:
    // The pop-in's progress, 0 to 1.
    void popIn (float progress);
    // Whether clicked is in a modal component other than one that holds the popover: a popup menu or
    // dialog opened in front of it.
    bool isInModalInFront (const juce::Component& clicked) const;
    // Esc from wherever focus is in the opener's window.
    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    juce::Component::SafePointer<juce::Component> escapeFrom;

    juce::Component::SafePointer<juce::Component> opener;
    Tween opening;
};

} // namespace staple
