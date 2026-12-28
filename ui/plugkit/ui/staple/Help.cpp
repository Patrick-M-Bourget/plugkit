// New in plugkit.
#include "Help.h"
#include "controls/DragHandle.h"

#include <typeinfo>

namespace staple
{

namespace
{
const juce::Identifier helpProperty { "plugkitHelp" }, helpTitleProperty { "plugkitHelpTitle" }, noHelpProperty { "plugkitNoHelp" },
    pointedAtProperty { "plugkitPointedAt" };

void collectWithoutHelp (const juce::Component& top, const juce::Component& component, bool includeHidden,
                         std::vector<const juce::Component*>& found)
{
    for (auto* child : component.getChildren())
    {
        if ((! includeHidden && ! child->isVisible()) || needsNoHelp (*child))
            continue;
        // A control's own parts (a slider's text box, a menu's label) are the control: it is listed once, by itself.
        if (isHelpedControl (*child))
        {
            if (helpAt (child, &top).isEmpty())
                found.push_back (child);
            continue;
        }
        collectWithoutHelp (top, *child, includeHidden, found);
    }
}

juce::String nameOf (const juce::Component& component)
{
    if (component.getTitle().isNotEmpty())
        return component.getTitle();
    if (component.getName().isNotEmpty())
        return component.getName();
    return typeid (component).name();
}
}

void setHelp (juce::Component& component, const juce::String& text, const juce::String& title)
{
    auto& properties = component.getProperties();
    if (text.isEmpty())
        properties.remove (helpProperty);
    else
        properties.set (helpProperty, text);
    if (title.isEmpty())
        properties.remove (helpTitleProperty);
    else
        properties.set (helpTitleProperty, title);
}

void setLiveHelp (juce::Component& component, const juce::String& text, const juce::String& title)
{
    component.getProperties().set ("plugkitLiveHelp", true);
    setHelp (component, text, title);
    if (component.getDescription() != text) component.setDescription (text);
}

juce::String helpTextOf (const juce::Component& component) { return component.getProperties()[helpProperty].toString(); }

Help helpAt (const juce::Component* component, const juce::Component* top)
{
    for (auto* c = component; c != nullptr; c = c->getParentComponent())
    {
        if (const auto text = helpTextOf (*c); text.isNotEmpty())
        {
            const auto title = c->getProperties()[helpTitleProperty].toString();
            return { title.isNotEmpty() ? title : c->getTitle().isNotEmpty() ? c->getTitle() : c->getName(), text };
        }
        if (c == top)
            break;
    }
    return {};
}

juce::String helpLineOf (const juce::String& tooltip)
{
    const int colon = tooltip.indexOf (": ");
    // Only a short name before the colon: a sentence with a colon in it stays whole.
    if (colon <= 0 || colon > 24)
        return tooltip;
    const auto rest = tooltip.substring (colon + 2);
    return rest.substring (0, 1).toUpperCase() + rest.substring (1);
}

void setNeedsNoHelp (juce::Component& component, bool needsNone)
{
    if (needsNone)
        component.getProperties().set (noHelpProperty, true);
    else
        component.getProperties().remove (noHelpProperty);
}

bool needsNoHelp (const juce::Component& component) { return component.getProperties()[noHelpProperty]; }

void setPointedAt (juce::Component& component) { component.getProperties().set (pointedAtProperty, true); }

bool isHelpedControl (const juce::Component& component)
{
    // A cursor of its own (a pointing hand, a resize arrow) says the pointer does something there.
    // getMouseCursor is a non-const getter; asking changes nothing.
    const auto cursor = const_cast<juce::Component&> (component).getMouseCursor();
    const bool ownCursor = cursor != juce::MouseCursor::NormalCursor && cursor != juce::MouseCursor::ParentCursor;
    return dynamic_cast<const juce::Slider*> (&component) != nullptr || dynamic_cast<const juce::Button*> (&component) != nullptr
           || dynamic_cast<const juce::ComboBox*> (&component) != nullptr
           || dynamic_cast<const juce::TextEditor*> (&component) != nullptr
           || dynamic_cast<const DragHandle*> (&component) != nullptr || component.getWantsKeyboardFocus() || ownCursor
           || static_cast<bool> (component.getProperties()[pointedAtProperty]);
}

std::vector<const juce::Component*> controlsWithoutHelp (const juce::Component& top, bool includeHidden)
{
    std::vector<const juce::Component*> found;
    collectWithoutHelp (top, top, includeHidden, found);
    return found;
}

juce::String describeControlsWithoutHelp (const juce::Component& top, bool includeHidden)
{
    juce::StringArray lines;
    for (const auto* control : controlsWithoutHelp (top, includeHidden))
    {
        juce::StringArray path { nameOf (*control) };
        for (auto* parent = control->getParentComponent(); parent != nullptr && parent != &top; parent = parent->getParentComponent())
            if (parent->getName().isNotEmpty() || parent->getTitle().isNotEmpty())
                path.insert (0, nameOf (*parent));
        lines.add (path.joinIntoString (" > "));
    }
    return lines.joinIntoString ("\n");
}

} // namespace staple
