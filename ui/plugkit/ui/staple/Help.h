#pragma once

// New in plugkit: what a control does, in a line, for the help strip (plugkit/ui/HelpStrip.h) to show while the pointer
// is over it (Pat, 2026-12-13: one label and tooltip system for the suite; help lives in a strip under the footer, not
// as a line under each knob or a hover tooltip).

#include <juce_gui_basics/juce_gui_basics.h>

namespace staple
{

// A control's help: its name and what it does.
struct Help
{
    juce::String title, text;
    bool isEmpty() const { return text.isEmpty(); }
    bool operator== (const Help&) const = default;
};

// Gives component a line saying what it does; an empty text takes it away. The help strip names the component by title
// where given, else by its own title, else its name.
void setHelp (juce::Component& component, const juce::String& text, const juce::String& title = {});
juce::String helpTextOf (const juce::Component& component);
// The help of component or of its nearest parent that has some, looking no further up than top (when given): what the
// help strip shows while the pointer is over component. Empty when none of them has any.
Help helpAt (const juce::Component* component, const juce::Component* top = nullptr);

} // namespace staple
