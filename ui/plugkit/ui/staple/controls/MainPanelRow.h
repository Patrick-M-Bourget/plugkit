#pragma once

// New in plugkit, for limiter1 (Dec 13): the main panel's row, the one arrangement of a plugin's up-front
// controls on its ControlSlab, as eq1's Band panel lays out its band: a side control at the left (eq1's filter type
// chip), the main knobs together in the middle (HeroControl columns, an open SlideOutPanel taking its room beside its
// knob), a side control at the right (eq1's Stereo chip), with a hairline between each side and the knobs. Either side
// may be left out (width 0), and then so is its hairline. The slab is as wide as the row and no wider, so no dead space
// sits between the controls, and the row is centred where the plugin puts it.
//
// A mode or type choice (limiter1's Style and Target, eq1's Analyzer) is never a side control: it is a FooterSelector
// dropdown in the bottom bar, after Global Bypass, the same place in every plugin. A side holds a control that belongs
// with the knobs themselves, as eq1's band type chip does.
//
// One row, two pieces: this file is its layout, and the knobs in its middle are always a HeroRow (HeroRow.h), which
// places the HeroControls and opens their slide-out panels on this file's columns and gaps. No plugin lays its main knobs
// out by hand. The plugin owns its controls (a ChoiceChip at a side, its HeroControls, added to its HeroRow), places
// the side controls and the HeroRow in the rectangles it gets back, and hands the hairlines to its ControlSlab
// (setDividers).
//
//   const int heroes = heroRow.idealWidth();   // staple::mainPanel::heroesWidth, plus an open panel's room
//   const int width = staple::mainPanel::slabWidth (typeChip.getIdealWidth(), heroes, 0);
//   ... slab.setBounds (centred, width wide) ...
//   const auto row = staple::mainPanel::layOut (content, typeChip.getIdealWidth(), heroes, 0,
//                                               faceCentreY, staple::tokens::footer::itemHeight);
//   typeChip.setBounds (row.left);
//   heroRow.setBounds (row.heroes.withHeight (heroRow.idealHeight()));
//   heroRow.onWidthChange = [this] { resized(); };  // the slab widens as a panel slides open
//   slab.setDividers (row.dividers);   // in the slab's coordinates: subtract its position

#include "plugkit/ui/staple/controls/ControlSlab.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

namespace staple::mainPanel
{

// Keep the small controls close to their labels beside a full-size wheel.
inline constexpr int wheelSideCentreToLabel = 53, wheelExtraGap = 14;

// A main knob's column (its 66 px face, the shadow and its name under it), the gap between two columns, the room
// between a side control and the knobs (the hairline in its middle), and the slab's extra room beyond its padding, for
// the » beside a knob's name.
inline constexpr int heroColumn = 92, heroGap = 6, sideGap = 18, extraRoom = 24;
// How far a hairline stays from the row's top and bottom.
inline constexpr int dividerInset = 8;

// count main knobs side by side, with openRoom more for the slide-out panels open beside them.
inline int heroesWidth (int count, int openRoom = 0)
{
    return count <= 0 ? openRoom : count * heroColumn + (count - 1) * heroGap + openRoom;
}

// The row's width: the sides (0 for none), each with its gap, and the knobs.
inline int rowWidth (int leftWidth, int heroes, int rightWidth)
{
    return (leftWidth > 0 ? leftWidth + sideGap : 0) + heroes + (rightWidth > 0 ? rightWidth + sideGap : 0);
}

// The slab that holds the row: the row, the slab's side padding and the extra room.
inline int slabWidth (int leftWidth, int heroes, int rightWidth)
{
    return rowWidth (leftWidth, heroes, rightWidth) + 2 * ControlSlab::paddingSide + extraRoom;
}

struct Row
{
    juce::Rectangle<int> left, heroes, right;  // left and right empty when left out
    std::vector<juce::Rectangle<int>> dividers; // 1 px wide, in the same coordinates as content
};

// The row centred in content (the slab's inside: its padding taken off), content's height tall: each side
// sideHeight tall, centred on faceCentreY (the knobs' faces), and a hairline in the middle of each side's gap.
inline Row layOut (juce::Rectangle<int> content, int leftWidth, int heroes, int rightWidth, int faceCentreY, int sideHeight)
{
    Row row;
    int x = content.getCentreX() - rowWidth (leftWidth, heroes, rightWidth) / 2;
    const auto side = [&] (int width) { return juce::Rectangle<int> (x, faceCentreY - sideHeight / 2, width, sideHeight); };
    const auto divider = [&] (int at) {
        row.dividers.push_back ({ at, content.getY() + dividerInset, 1, std::max (0, content.getHeight() - 2 * dividerInset) });
    };
    if (leftWidth > 0)
    {
        row.left = side (leftWidth);
        x += leftWidth;
        divider (x + sideGap / 2);
        x += sideGap;
    }
    row.heroes = { x, content.getY(), heroes, content.getHeight() };
    x += heroes;
    if (rightWidth > 0)
    {
        x += sideGap;
        divider (x - sideGap / 2);
        row.right = side (rightWidth);
    }
    return row;
}

} // namespace staple::mainPanel
