#pragma once

// New in plugkit: how a control row shares out the width it doesn't need, the same in every plugin (Pat, 2026-12-13:
// as refined as eq1). A group's knobs keep their column width; the spare width goes into the spaces between groups
// and at the row's two ends, equally, so the row sits centred with its groups evenly apart rather than its knobs
// pulled wide.

#include <algorithm>
#include <numeric>
#include <vector>

namespace staple
{

// The left edge of each group, from the row's left (0), for groups of these widths in a row this wide, at least minGap
// apart. The spare width beyond the groups and their gaps is shared equally among the gaps and the row's two ends;
// with none spare, the groups sit minGap apart from the row's left, and the caller shrinks them first.
inline std::vector<int> spreadEvenly (int rowWidth, const std::vector<int>& widths, int minGap)
{
    std::vector<int> lefts;
    if (widths.empty())
        return lefts;
    const int groups = static_cast<int> (widths.size());
    const int needed = std::accumulate (widths.begin(), widths.end(), 0) + (groups - 1) * minGap;
    const int spare = std::max (0, rowWidth - needed);
    const int spaces = groups + 1;
    int x = spare / spaces + (spare % spaces) / 2;
    for (int i = 0; i < groups; ++i)
    {
        lefts.push_back (x);
        x += widths[static_cast<size_t> (i)] + minGap + spare / spaces;
    }
    return lefts;
}

} // namespace staple
