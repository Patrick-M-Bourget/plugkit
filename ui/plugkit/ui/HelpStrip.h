#pragma once

// New in plugkit: Pat's thin helper strip (2026-12-13), under the footer of every plugin, as Ableton's info view shows
// what is under the pointer. It takes the lines that used to sit under each knob, so the controls show only their names
// (as eq1's do) and the Knob Readout keeps hover for the value.

#include "staple/Help.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/Tween.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace plugkit::ui
{

// A thin strip along the bottom of the editor. While the pointer is over a control in watched that has help
// (staple::setHelp), it shows the control's name in text1 and what it does in text2; elsewhere it says, in text3, to
// point at a control. A chevron at its right closes it to a lip that only offers to open it again ("Help", chevron up),
// and opens it. It starts open; whether it is open is the user's, kept across instances (Session::isHelpStripOpen),
// not a parameter, so it takes no undo step. Its button is titled for a screen reader; it is not in Tab's order, so a
// plugin's controls keep theirs.
class HelpStrip final : public juce::Component, private juce::Timer
{
public:
    explicit HelpStrip (juce::Component& watched);
    ~HelpStrip() override;

    static constexpr int openHeight = 22, closedHeight = 14;
    int idealHeight() const { return open ? openHeight : closedHeight; }

    bool isOpen() const { return open; }
    // Shows it open or closed without calling onToggle (an editor showing what the user last chose).
    void setOpen (bool isOpen);
    // After a click on its chevron or lip, or Space or Return on it.
    std::function<void (bool open)> onToggle;

    // What it shows: the help of the control under the pointer, or none.
    const staple::Help& shown() const { return help; }
    // Shows the help of component (or its nearest parent with some), as the pointer over it does.
    void showHelpOf (const juce::Component* component);

    static inline const juce::String idleText { "Hover or press Tab for help." };

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;

    juce::Button& toggleButton() { return toggle; }

private:
    // Every pointer move in the app, kept to those over watched.
    struct Watcher final : juce::MouseListener
    {
        explicit Watcher (HelpStrip& s) : strip (s) {}
        void mouseMove (const juce::MouseEvent& e) override { strip.follow (e); }
        void mouseDown (const juce::MouseEvent& e) override { strip.follow (e); }
        void mouseUp (const juce::MouseEvent& e) override { strip.follow (e); }
        void mouseDrag (const juce::MouseEvent& e) override { strip.follow (e); }
        void mouseEnter (const juce::MouseEvent& e) override { strip.follow (e); }
        void mouseExit (const juce::MouseEvent& e) override
        {
            if (strip.liveTarget != nullptr && e.eventComponent == strip.liveTarget.getComponent())
                strip.showHelpOf (nullptr);
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails&) override { strip.follow (e); }
        HelpStrip& strip;
    };
    void follow (const juce::MouseEvent& e);
    void showState();
    void timerCallback() override;
    // Refresh the active meter, trim or time control only while help is open.
    juce::Component::SafePointer<juce::Component> liveTarget;

    juce::Component& watched;
    Watcher watcher { *this };
    staple::IconButton toggle;
    staple::Help help, outgoing;
    bool open = true;
    staple::Tween reveal { staple::tokens::motion::dur1Ms, 1.0f };
};

} // namespace plugkit::ui
