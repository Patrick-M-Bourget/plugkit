// New in plugkit.
#include "Help.h"

namespace staple
{

namespace
{
const juce::Identifier helpProperty { "plugkitHelp" }, helpTitleProperty { "plugkitHelpTitle" };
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

} // namespace staple
