#pragma once

// New in plugkit for the refined look (after FabFilter Pro-R 2's Vintage selector, 2026-12-14): reverb1's choice of
// display view (Tail, Room, Field, Frequency) in its header. Since plugkit#393's follow-up plugkit#394 it can also drive
// a choice parameter (limiter1's Style on its strip, as Pro-L 2's Style pill above its timing knobs).

#include "IconButton.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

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

    // Optional previous/next controls around the choice menu.
    void setNavigationEnabled (bool enabled);
    void resized() override;
    void setChoices (const juce::StringArray& names);
    const juce::StringArray& getChoices() const { return choices; }
    // Sets the current choice without calling onChange.
    void setCurrent (int index);
    int getCurrent() const { return current; }
    juce::String currentName() const { return choices[current]; }
    std::function<void (int index)> onChange;

    // Drives a choice parameter (opt-in; a view selector calls none of these): its choices become the menu, the
    // current choice follows the host and automation, and a pick is one gesture (one undo step). onChange is still
    // called on a pick. Detaches when the selector goes.
    void attach (juce::AudioParameterChoice& parameter, juce::UndoManager* undoManager = nullptr);
    bool isAttached() const { return attachment != nullptr; }
    // A small UPPERCASE caption over the button ("STYLE"), in the refined label style; idealHeight() makes room for it.
    void setCaption (const juce::String& caption);
    juce::String getCaption() const { return caption; }
    // A help line per choice: the selector's help (staple::setHelp, shown in the help strip) becomes
    // "<title>: <current choice's line>" and follows the choice.
    void setChoiceHelp (const juce::StringArray& lines);
    // How tall it wants to be: the button, with the caption's line over it where there is one.
    int idealHeight() const;
    static constexpr int captionHeight = 16;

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
    juce::Rectangle<float> boxArea() const;
    void updateHelp();

    void step (int direction);
    std::unique_ptr<juce::Button> previous, next;
    juce::String caption;
    juce::StringArray choiceHelp;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::StringArray choices;
    int current = 0;
    bool menuOpen = false;
};

} // namespace staple
