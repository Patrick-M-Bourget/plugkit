// Copied from eq1's plugin/staple/Accessibility.cpp (eq1 at dbb1127); listed in eq1#231.

#include "Accessibility.h"

namespace staple::accessibility
{

namespace
{
// A value a screen reader reads but can't set.
class ReadOnlyText final : public juce::AccessibilityTextValueInterface
{
public:
    explicit ReadOnlyText (std::function<juce::String()> text) : read (std::move (text)) {}
    bool isReadOnly() const override { return true; }
    juce::String getCurrentValueAsString() const override { return read(); }
    void setValueAsString (const juce::String&) override {}

private:
    std::function<juce::String()> read;
};

class Handler final : public juce::AccessibilityHandler
{
public:
    Handler (juce::Component& c, juce::AccessibilityRole role, std::function<juce::String()> value, std::function<void()> press, std::function<bool()> expanded)
        : juce::AccessibilityHandler (c,
                                      role,
                                      press != nullptr ? juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press, std::move (press))
                                                       : juce::AccessibilityActions(),
                                      value != nullptr ? Interfaces { std::make_unique<ReadOnlyText> (std::move (value)) } : Interfaces {}),
          isExpanded (std::move (expanded))
    {
    }

    juce::AccessibleState getCurrentState() const override
    {
        auto state = juce::AccessibilityHandler::getCurrentState();
        if (! isExpanded) return state;
        state = state.withExpandable();
        return isExpanded() ? state.withExpanded() : state.withCollapsed();
    }

private:
    std::function<bool()> isExpanded;
};
} // namespace

std::unique_ptr<juce::AccessibilityHandler> handler (juce::Component& component,
                                                     juce::AccessibilityRole role,
                                                     std::function<juce::String()> value,
                                                     std::function<void()> press, std::function<bool()> expanded)
{
    return std::make_unique<Handler> (component, role, std::move (value), std::move (press), std::move (expanded));
}

} // namespace staple::accessibility
