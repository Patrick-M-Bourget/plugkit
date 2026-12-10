// What DisplayGeometry does: Frequency to x (log scale) and dB to y, and their inverses frequencyAt and dbAt, their ends, their middles, frequencyAt's clamp and the round trips.

#include "plugkit/ui/display/DisplayGeometry.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using plugkit::ui::display::DisplayGeometry;

namespace
{
constexpr int width = 1134;
constexpr int height = 612;
constexpr double sqrtOf300000 = 547.7225575052469; // sqrt(10 * 30000), what frequencyAt(width / 2) must give back

DisplayGeometry geometry { .width = width, .height = height };
} // namespace

TEST_CASE ("DisplayGeometry: the ends of xOf are exact")
{
    CHECK (geometry.xOf (10.0) == 0.0f);
    CHECK (geometry.xOf (30000.0) == static_cast<float> (width));
}

TEST_CASE ("DisplayGeometry: xOf puts the log-middle frequency at the middle")
{
    CHECK_THAT (geometry.xOf (std::sqrt (10.0 * 30000.0)), WithinAbs (static_cast<float> (width / 2), 1e-3f));
}

TEST_CASE ("DisplayGeometry: xOf follows its own range")
{
    const DisplayGeometry own { .width = width, .height = height, .lowestFrequency = 20.0, .highestFrequency = 20000.0 };
    CHECK (own.xOf (20.0) == 0.0f);
    CHECK (own.xOf (20000.0) == static_cast<float> (width));
    CHECK_THAT (own.xOf (std::sqrt (20.0 * 20000.0)), WithinAbs (static_cast<float> (width / 2), 1e-3f));
}

TEST_CASE ("DisplayGeometry: the ends of frequencyAt are exact, its middle is the log-middle")
{
    CHECK (geometry.frequencyAt (0.0f) == 10.0);
    CHECK (geometry.frequencyAt (static_cast<float> (width)) == 30000.0);
    CHECK_THAT (geometry.frequencyAt (static_cast<float> (width / 2)), WithinRel (sqrtOf300000, 1e-6));
}

TEST_CASE ("DisplayGeometry: frequencyAt clamps outside the display")
{
    CHECK (geometry.frequencyAt (-50.0f) == 10.0);
    CHECK (geometry.frequencyAt (static_cast<float> (width + 50)) == 30000.0);
    CHECK (geometry.frequencyAt (-0.5f) == 10.0);
    CHECK (geometry.frequencyAt (static_cast<float> (width + 0.5f)) == 30000.0);
}

TEST_CASE ("DisplayGeometry: frequencyAt undoes xOf across the range")
{
    for (const auto f : { 20.0, 100.0, 1000.0, 12345.0, 20000.0 })
        CHECK_THAT (geometry.frequencyAt (geometry.xOf (f)), WithinRel (f, 1e-5));
}

TEST_CASE ("DisplayGeometry: yOf puts 0 dB in the middle and the range at the handle radius")
{
    CHECK (geometry.yOf (0.0) == 306.0f);
    CHECK (geometry.yOf (12.0) == 9.0f);
    CHECK (geometry.yOf (-12.0) == 603.0f);
    CHECK (geometry.yOf (6.0) == 157.5f);
}

TEST_CASE ("DisplayGeometry: yOf follows its own range")
{
    const DisplayGeometry small { .width = width, .height = height, .rangeDb = 6 };
    CHECK (small.yOf (6.0) == 9.0f);
    CHECK (small.yOf (-6.0) == 603.0f);
}

TEST_CASE ("DisplayGeometry: yOf is not clamped")
{
    // 12 dB above the range: 306 - (24 / 12) * 297.
    CHECK (geometry.yOf (24.0) == -288.0f);
}

TEST_CASE ("DisplayGeometry: dbAt undoes yOf across the range")
{
    CHECK (geometry.dbAt (306.0f) == 0.0);
    CHECK (geometry.dbAt (9.0f) == 12.0);
    CHECK (geometry.dbAt (603.0f) == -12.0);
    for (const auto db : { -12.0, -3.5, 0.0, 7.25, 12.0 })
        CHECK_THAT (geometry.dbAt (geometry.yOf (db)), WithinAbs (db, 1e-3));
}

TEST_CASE ("DisplayGeometry: dbAt is not clamped")
{
    // The very top of the display, above the range: (306 - 0) / 297 * 12.
    CHECK_THAT (geometry.dbAt (0.0f), WithinAbs (306.0 / 297.0 * 12.0, 1e-6));
}
