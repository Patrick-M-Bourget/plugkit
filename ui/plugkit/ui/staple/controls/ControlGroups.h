#pragma once

// New in plugkit (limiter1's tray and Compact strip, after FabFilter Pro-L 2; spec "limiter1 UI spec", Dec 13).

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace staple
{

// A row of controls in captioned groups, as Pro-L 2's advanced panel and Compact strip have them: each group's caption
// over its controls ("TIMING", "CHANNEL LINKING"), in captionFont upper-cased, and a hairline between the groups. The
// caller owns the controls and attaches them; the groups make them children and lay them out, each in a cell of the
// group's cell width and the row's cell height, centred under the caption. Used in a DisplayTray, and as a plugin's
// Compact strip, so a control sits under the same caption in every view and every plugin. It only paints the captions
// and the lines, and lets every click through to the controls.
class ControlGroups final : public juce::Component
{
public:
    struct Group
    {
        juce::String caption;
        std::vector<juce::Component*> controls;
        // The width of each control's cell; 0 takes the row's (setCellSize).
        int cellWidth = 0;
    };

    ControlGroups();

    void setGroups (std::vector<Group> groups);
    // Each cell's size where a group gives no width of its own, and the gap between cells in a group.
    void setCellSize (int width, int height, int gap = 6);

    // The size the groups need: their cells (or their caption, if wider) side by side with the dividers between, and the
    // caption line over the cells.
    int idealWidth() const;
    int idealHeight() const;
    int numGroups() const { return static_cast<int> (groups.size()); }
    // Laid out: a group's caption, its cells, and the hairlines between the groups.
    juce::Rectangle<int> captionArea (int group) const;
    juce::Rectangle<int> groupArea (int group) const;
    std::vector<juce::Rectangle<int>> dividers() const;

    static constexpr int captionHeight = 18, captionGap = 6, dividerGap = 16;

    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    int widthOf (const Group& group) const;
    int cellsWidth (const Group& group) const;
    int cellWidthOf (const Group& group) const { return group.cellWidth > 0 ? group.cellWidth : cellWidth; }

    std::vector<Group> groups;
    std::vector<juce::Rectangle<int>> areas;
    int cellWidth = 64, cellHeight = 72, cellGap = 6;
};

} // namespace staple
