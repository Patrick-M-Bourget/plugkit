// New in plugkit: the captioned control groups (ControlGroups.h).

#include "plugkit/ui/staple/LookAndFeel.h"
#include "ControlGroups.h"

#include "../Fonts.h"
#include "../Tokens.h"

namespace staple
{

ControlGroups::ControlGroups()
{
    setInterceptsMouseClicks (false, true);
    setTitle ("Controls");
}

void ControlGroups::setGroups (std::vector<Group> newGroups)
{
    for (auto& group : groups)
        for (auto* control : group.controls)
            if (control != nullptr && control->getParentComponent() == this)
                removeChildComponent (control);
    groups = std::move (newGroups);
    for (auto& group : groups)
        for (auto* control : group.controls)
            if (control != nullptr)
                addAndMakeVisible (*control);
    resized();
    repaint();
}

void ControlGroups::setCellSize (int width, int height, int gap)
{
    cellWidth = width;
    cellHeight = height;
    cellGap = gap;
    resized();
}

int ControlGroups::cellsWidth (const Group& group) const
{
    const int n = static_cast<int> (group.controls.size());
    return n * cellWidthOf (group) + std::max (0, n - 1) * cellGap;
}

int ControlGroups::widthOf (const Group& group) const
{
    return std::max (cellsWidth (group), textWidth (captionFont(), group.caption.toUpperCase()));
}

int ControlGroups::idealWidth() const
{
    int width = 0;
    for (const auto& group : groups)
        width += widthOf (group);
    return width + std::max (0, numGroups() - 1) * (2 * dividerGap + 1);
}

int ControlGroups::idealHeight() const { return captionHeight + captionGap + cellHeight; }

juce::Rectangle<int> ControlGroups::groupArea (int group) const
{
    return juce::isPositiveAndBelow (group, static_cast<int> (areas.size())) ? areas[static_cast<size_t> (group)] : juce::Rectangle<int>();
}

juce::Rectangle<int> ControlGroups::captionArea (int group) const { return groupArea (group).withHeight (captionHeight); }

std::vector<juce::Rectangle<int>> ControlGroups::dividers() const
{
    std::vector<juce::Rectangle<int>> lines;
    for (size_t i = 1; i < areas.size(); ++i)
        lines.push_back ({ areas[i].getX() - dividerGap - 1, areas[i].getY() + captionHeight / 2, 1, idealHeight() - captionHeight / 2 });
    return lines;
}

void ControlGroups::resized()
{
    areas.clear();
    // The spare width, if any, goes evenly between the groups, so a row wider than it needs keeps its groups spread.
    const int spare = std::max (0, getWidth() - idealWidth());
    const int spread = numGroups() > 1 ? spare / (numGroups() - 1) : 0;
    int x = numGroups() > 1 ? 0 : spare / 2;
    const int top = std::max (0, (getHeight() - idealHeight()) / 2);
    for (const auto& group : groups)
    {
        const int width = widthOf (group);
        areas.push_back ({ x, top, width, idealHeight() });
        int cellX = x + (width - cellsWidth (group)) / 2;
        for (auto* control : group.controls)
        {
            if (control != nullptr)
                control->setBounds (cellX, top + captionHeight + captionGap, cellWidthOf (group), cellHeight);
            cellX += cellWidthOf (group) + cellGap;
        }
        x += width + 2 * dividerGap + 1 + spread;
    }
}

void ControlGroups::paint (juce::Graphics& g)
{
    g.setFont (captionFont());
    for (int i = 0; i < numGroups(); ++i)
    {
        // The suite's group caption (captionFont): delay1's and reverb1's "DELAY", comp1's "COMPRESSOR".
        g.setColour (LookAndFeel::accent (*this, tokens::colour::curveMain));
        g.drawText (groups[static_cast<size_t> (i)].caption.toUpperCase(), captionArea (i), juce::Justification::centred, false);
    }
    g.setColour (tokens::colour::line2);
    for (const auto& line : dividers())
        g.fillRect (line);
}

} // namespace staple
