#pragma once

// New in plugkit for the refined look (after FabFilter Pro-R 2's Vintage selector, 2026-12-14): reverb1's choice of
// display view (Tail, Room, Field, Frequency) in its header.

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace staple
{

// A dropdown of a few named choices that are the editor's own, not a parameter (which display view shows): the current
// one's name centred on it with a chevron at its right. Clear at rest, its name in text2 and its curved underline faint;
// hovered or open, a fill2 ground, text1, and the underline lit. A click, Space or Return opens a menu of the choices
// tokens::tab::menuWidth wide, a tick on the current one; picking one sets it and calls onChange. A screen reader reads
// it as its title and the current choice.
class ViewSelector final : public juce::Button
{
public:
    explicit ViewSelector (const juce::String& title = "View");

    void setChoices (const juce::StringArray& names);
    const juce::StringArray& getChoices() const { return choices; }
    // Sets the current choice without calling onChange.
    void setCurrent (int index);
    int getCurrent() const { return current; }
    juce::String currentName() const { return choices[current]; }
    std::function<void (int index)> onChange;

    // Opens the menu, as a click does.
    void showMenu();
    bool isMenuOpen() const { return menuOpen; }
    // Picks a choice as its menu item does: sets it and calls onChange where it changed.
    void pick (int index);

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    void clicked() override { showMenu(); }
    bool keyPressed (const juce::KeyPress& key) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    juce::StringArray choices;
    int current = 0;
    bool menuOpen = false;
};

} // namespace staple
