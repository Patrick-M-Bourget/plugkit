#pragma once

// New in plugkit: what a control does, in a line, for the help strip (plugkit/ui/HelpStrip.h) to show while the pointer
// is over it (Pat, 2026-12-13: one label and tooltip system for the suite; help lives in a strip under the footer, not
// as a line under each knob or a hover tooltip).

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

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
// Refresh a changing description while focus or the pointer stays on the control.
void setLiveHelp (juce::Component& component, const juce::String& text, const juce::String& title = {});
juce::String helpTextOf (const juce::Component& component);
// The help of component or of its nearest parent that has some, looking no further up than top (when given): what the
// help strip shows while the pointer is over component. Empty when none of them has any.
Help helpAt (const juce::Component* component, const juce::Component* top = nullptr);

// A tooltip's text as a help line: without a leading "Name: ", which the help strip shows as the title.
juce::String helpLineOf (const juce::String& tooltip);

// Marks component as needing no help line of its own (setHelp's check below then passes over it and everything in it):
// for a part of a control the strip already explains through its parent, or a control the user never points at.
void setNeedsNoHelp (juce::Component& component, bool needsNone = true);
bool needsNoHelp (const juce::Component& component);

// Marks component as one the user points at and works (a press, a drag or a double-click does something), for a
// component isHelpedControl can't otherwise tell: one that takes no keyboard focus and keeps the normal cursor.
void setPointedAt (juce::Component& component);

// Whether component is a control the user points at and works: a slider, button, combo box, text editor or drag handle
// (staple::DragHandle), anything that takes keyboard focus or shows a cursor of its own, or one marked setPointedAt.
bool isHelpedControl (const juce::Component& component);
// Every control (isHelpedControl) in top, at any depth, that the help strip would show nothing for (helpAt (c, &top) is
// empty): what a plugin's test checks is empty, so that every control says what it does. Only showing ones by default;
// hidden ones too with includeHidden (a closed slide-out's). Passes over setNeedsNoHelp's and everything in them, and
// over a control's own parts (a slider's text box): the control is listed once.
std::vector<const juce::Component*> controlsWithoutHelp (const juce::Component& top, bool includeHidden = false);
// The same controls, one per line, each named by its title, else its name, else its class, with the names of the
// components it sits in: for a failing test's message. Empty when every control has help.
juce::String describeControlsWithoutHelp (const juce::Component& top, bool includeHidden = false);

} // namespace staple
