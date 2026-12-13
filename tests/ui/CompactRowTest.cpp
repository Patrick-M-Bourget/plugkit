// staple::compactRow, the Compact view's row (CompactRow.h): the slab centred in what the meters leave,
// its columns side by side under the bell. Pure layout: box the slab and the meters, then the columns' count.

#include "plugkit/ui/staple/controls/CompactRow.h"

#include <catch2/catch_test_macros.hpp>

namespace compactRow = staple::compactRow;

TEST_CASE ("Compact row: the slab centred in the room the meters leave, its columns side by side under the bell")
{
    CHECK (compactRow::slabWidth (0) == 52);
    CHECK (compactRow::slabWidth (1) == 212);
    CHECK (compactRow::slabWidth (3) == 548);
    CHECK (compactRow::slabHeight (150) == 202);

    const auto even = compactRow::layOut ({ 0, 0, 1000, 300 }, 3, 150, 100);
    CHECK (even.meters == juce::Rectangle<int> (900, 0, 100, 300));
    CHECK (even.slab == juce::Rectangle<int> (164, 49, 548, 202));
    REQUIRE (even.controls.size() == 3);
    CHECK (even.controls[0] == juce::Rectangle<int> (190, 87, 160, 150));
    CHECK (even.controls[1] == juce::Rectangle<int> (358, 87, 160, 150));
    CHECK (even.controls[2] == juce::Rectangle<int> (526, 87, 160, 150));

    const auto odd = compactRow::layOut ({ 10, 20, 501, 250 }, 1, 100, 0);
    CHECK (odd.meters == juce::Rectangle<int> (511, 20, 0, 250));
    CHECK (odd.slab == juce::Rectangle<int> (142, 69, 212, 152));
    REQUIRE (odd.controls.size() == 1);
    CHECK (odd.controls[0] == juce::Rectangle<int> (168, 107, 160, 100));
}

TEST_CASE ("Compact row: in a body too small, the slab is the room left, and no controls means no columns")
{
    const auto small = compactRow::layOut ({ 0, 0, 500, 120 }, 3, 150, 60);
    CHECK (small.meters == juce::Rectangle<int> (440, 0, 60, 120));
    CHECK (small.slab == juce::Rectangle<int> (0, 0, 416, 120));
    CHECK (small.controls.size() == 3);

    const auto empty = compactRow::layOut ({ 0, 0, 1000, 300 }, 0, 150, 100);
    CHECK (empty.controls.empty());
    CHECK (empty.slab == juce::Rectangle<int> (412, 49, 52, 202));
}
