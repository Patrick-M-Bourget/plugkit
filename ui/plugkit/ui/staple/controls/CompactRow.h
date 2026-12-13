#pragma once

// New in plugkit, for limiter1 (Pat, 2026-12-13: a Full and a Compact view, as FabFilter Pro-L 2 has them): the Compact
// view's body, the one arrangement of a plugin's main controls there, so every plugin's Compact view looks alike.
//
// The Compact view (Session::View) has no display: the plugin's main controls as heroes (HeroControl at
// tokens::knob::hero, 120 px), side by side on the suite's floating bell slab (ControlSlab, eq1's shape) in the middle of the room the meters leave,
// and the plugin's meters at the body's right as in its Full view. Nothing else: no slide-out panels, no advanced row
// (the footer's Advanced hides), no display toggles; those are the Full view's. The header, the footer's bottom bar
// and the help strip stay as they are.
//
// Layout only: the plugin owns its controls, its slab and its meters, and places them in the rectangles it gets back.
//
//   const auto row = staple::compactRow::layOut (body, 3, gainHero.idealHeight(), metersWidth);
//   slab.setBounds (row.slab);
//   for (size_t i = 0; i < heroes.size(); ++i)
//       heroes[i]->setBounds (row.controls[i]);
//   ... the meters in row.meters ...

#include "plugkit/ui/staple/controls/ControlSlab.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <vector>

namespace staple::compactRow
{

// A main control's column (its 120 px face, the shadow and its name under it), the gap between two columns, and the
// room between the slab and the meters.
inline constexpr int column = 160, gap = 8, metersGap = 24;

// The slab's width and height for count controls controlHeight tall: the row inside the slab's padding, under its bell.
inline int slabWidth (int count) { return count * column + std::max (0, count - 1) * gap + 2 * ControlSlab::paddingSide; }
inline int slabHeight (int controlHeight) { return ControlSlab::bell + ControlSlab::paddingTop + controlHeight + ControlSlab::paddingBottom; }

struct Layout
{
    juce::Rectangle<int> slab, meters;
    std::vector<juce::Rectangle<int>> controls; // left to right
};

// count controls, each controlHeight tall, on a slab centred in what the meters (metersWidth, at the body's right) leave
// of body, and no larger than that room.
inline Layout layOut (juce::Rectangle<int> body, int count, int controlHeight, int metersWidth)
{
    Layout layout;
    layout.meters = body.removeFromRight (metersWidth);
    body.removeFromRight (metersGap);
    layout.slab = juce::Rectangle<int> (std::min (body.getWidth(), slabWidth (count)), std::min (body.getHeight(), slabHeight (controlHeight)))
                      .withCentre (body.getCentre());
    const auto content = ControlSlab::contentArea (layout.slab);
    const int row = count * column + std::max (0, count - 1) * gap;
    int x = content.getCentreX() - row / 2;
    for (int i = 0; i < count; ++i)
    {
        layout.controls.emplace_back (x, content.getY(), column, controlHeight);
        x += column + gap;
    }
    return layout;
}

} // namespace staple::compactRow
