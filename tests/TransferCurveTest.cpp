// The Transfer Curve, ported from comp1's tests/engine/TransferCurveTest.cpp (comp1 at 754016a): dyn-lab's tables, read
// off the curve and off the shared compressor model (DynamicsModel.h) at a steady level, in place of comp1's Engine.
// The tests of comp1's other Characters stay in comp1. New here: the curve's shape, checked directly.

#include "DynamicsModel.h"

#include "plugkit/TransferCurve.h"
#include "plugkit/test/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace plugkit;
using dynamics::Curve;
using dynamics::gainReduction;

namespace
{

// A steady input level in dB, and the output level dyn-lab gives for it.
struct Row
{
    double inputDb;
    double outputDb;
};

struct Table
{
    std::string command; // the dyn-lab command that printed rows
    test::CompressorSettings settings;
    std::vector<Row> rows;
};

constexpr double infinity = std::numeric_limits<double>::infinity();

// Each table is the output of the dyn-lab command named with it, copied as printed (to 0.01 dB) into comp1's test.
const std::vector<Table>& tables()
{
    static const std::vector<Table> all {
        { "python3 tools/dyn-lab/dynlab.py transfer",
          {},
          { { -33.00, -33.00 }, { -30.00, -30.00 }, { -27.00, -27.00 }, { -24.00, -24.00 }, { -21.00, -21.00 },
            { -18.00, -18.56 }, { -15.00, -17.25 }, { -12.00, -16.50 }, { -9.00, -15.75 }, { -6.00, -15.00 },
            { -3.00, -14.25 }, { 0.00, -13.50 }, { 3.00, -12.75 }, { 6.00, -12.00 }, { 9.00, -11.25 } } },
        { "python3 tools/dyn-lab/dynlab.py transfer --ratio inf",
          { .ratio = infinity },
          { { -33.00, -33.00 }, { -30.00, -30.00 }, { -27.00, -27.00 }, { -24.00, -24.00 }, { -21.00, -21.00 },
            { -18.00, -18.75 }, { -15.00, -18.00 }, { -12.00, -18.00 }, { -9.00, -18.00 }, { -6.00, -18.00 },
            { -3.00, -18.00 }, { 0.00, -18.00 }, { 3.00, -18.00 }, { 6.00, -18.00 }, { 9.00, -18.00 } } },
        { "python3 tools/dyn-lab/dynlab.py transfer --knee 0",
          { .kneeDb = 0.0 },
          { { -30.00, -30.00 }, { -27.00, -27.00 }, { -24.00, -24.00 }, { -21.00, -21.00 }, { -18.00, -18.00 },
            { -15.00, -17.25 }, { -12.00, -16.50 }, { -9.00, -15.75 }, { -6.00, -15.00 }, { -3.00, -14.25 },
            { 0.00, -13.50 }, { 3.00, -12.75 }, { 6.00, -12.00 } } },
        { "python3 tools/dyn-lab/dynlab.py transfer --knee 72",
          { .kneeDb = 72.0 },
          { { -66.00, -66.00 }, { -63.00, -63.00 }, { -60.00, -60.00 }, { -57.00, -57.00 }, { -54.00, -54.00 },
            { -51.00, -51.05 }, { -48.00, -48.19 }, { -45.00, -45.42 }, { -42.00, -42.75 }, { -39.00, -40.17 },
            { -36.00, -37.69 }, { -33.00, -35.30 }, { -30.00, -33.00 }, { -27.00, -30.80 }, { -24.00, -28.69 },
            { -21.00, -26.67 }, { -18.00, -24.75 }, { -15.00, -22.92 }, { -12.00, -21.19 }, { -9.00, -19.55 },
            { -6.00, -18.00 }, { -3.00, -16.55 }, { 0.00, -15.19 }, { 3.00, -13.92 }, { 6.00, -12.75 },
            { 9.00, -11.67 }, { 12.00, -10.69 }, { 15.00, -9.80 }, { 18.00, -9.00 }, { 21.00, -8.25 },
            { 24.00, -7.50 }, { 27.00, -6.75 }, { 30.00, -6.00 }, { 33.00, -5.25 }, { 36.00, -4.50 },
            { 39.00, -3.75 }, { 42.00, -3.00 } } },
        { "python3 tools/dyn-lab/dynlab.py transfer --range 6",
          { .rangeDb = 6.0 },
          { { -33.00, -33.00 }, { -30.00, -30.00 }, { -27.00, -27.00 }, { -24.00, -24.00 }, { -21.00, -21.00 },
            { -18.00, -18.56 }, { -15.00, -17.25 }, { -12.00, -16.50 }, { -10.00, -16.00 }, { -9.00, -15.00 },
            { -6.00, -12.00 }, { -3.00, -9.00 }, { 0.00, -6.00 }, { 3.00, -3.00 }, { 6.00, 0.00 }, { 9.00, 3.00 } } },
    };
    return all;
}

Curve curveOf (const test::CompressorSettings& settings)
{
    return { .thresholdDb = settings.thresholdDb, .inverseRatio = 1.0 / settings.ratio, .kneeDb = settings.kneeDb, .rangeDb = settings.rangeDb };
}

} // namespace

TEST_CASE ("The Transfer Curve follows dyn-lab's tables within 0.01 dB")
{
    const auto& table = GENERATE (from_range (tables()));
    CAPTURE (table.command);
    const auto curve = curveOf (table.settings);
    for (const auto& row : table.rows)
    {
        CAPTURE (row.inputDb);
        CHECK (std::abs (row.inputDb - gainReduction (row.inputDb, curve) - row.outputDb) <= 0.01);
    }
}

TEST_CASE ("At a steady level the detector settles on dyn-lab's Transfer Curve within 0.01 dB")
{
    const auto& table = GENERATE (from_range (tables()));
    CAPTURE (table.command);
    for (const auto& row : table.rows)
    {
        CAPTURE (row.inputDb);
        // Half a second at the level, for the Gain Reduction to settle (Attack is 10 ms in every table).
        test::Compressor compressor (table.settings, 48000.0);
        const auto reduction = compressor.process (test::steadyLevel (1, 24000, row.inputDb).front());
        CHECK (std::abs (row.inputDb - reduction.back() - row.outputDb) <= 0.01);
    }
}

TEST_CASE ("The Transfer Curve takes nothing off below the Knee or at 1:1, silence included")
{
    const double silence = -std::numeric_limits<double>::infinity();
    for (const double kneeDb : { 0.0, 6.0, 24.0 })
    {
        CAPTURE (kneeDb);
        const Curve curve { .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = kneeDb, .rangeDb = 40.0 };
        CHECK (gainReduction (silence, curve) == 0.0);
        CHECK (gainReduction (-20.0 - kneeDb / 2.0, curve) == 0.0);
        CHECK (gainReduction (-60.0, curve) == 0.0);
    }
    const Curve unity { .thresholdDb = -20.0, .inverseRatio = 1.0, .kneeDb = 6.0, .rangeDb = 40.0 };
    for (const double levelDb : { silence, -40.0, -20.0, 0.0, 24.0 })
        CHECK (gainReduction (levelDb, unity) == 0.0);
}

TEST_CASE ("Above the Knee the Transfer Curve takes off (1 - 1/Ratio) of the level over Threshold, up to Range")
{
    const Curve curve { .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = 6.0, .rangeDb = 30.0 };
    for (const double overDb : { 3.0, 5.0, 10.0, 20.0, 39.0 })
    {
        CAPTURE (overDb);
        CHECK (std::abs (gainReduction (-20.0 + overDb, curve) - 0.75 * overDb) <= 1.0e-12);
    }
    // 0.75 dB of reduction per dB over reaches Range, 30 dB, at 40 dB over, and stays there.
    for (const double overDb : { 40.0, 41.0, 60.0, 200.0 })
        CHECK (gainReduction (-20.0 + overDb, curve) == 30.0);
    // A hard knee is a corner at Threshold.
    const Curve hard { .thresholdDb = -20.0, .inverseRatio = 0.25, .kneeDb = 0.0, .rangeDb = 30.0 };
    CHECK (gainReduction (-20.0, hard) == 0.0);
    CHECK (std::abs (gainReduction (-19.0, hard) - 0.75) <= 1.0e-12);
}

TEST_CASE ("Across the Knee the Transfer Curve rises smoothly, meeting both lines with their slopes")
{
    const double kneeDb = GENERATE (1.0, 6.0, 24.0, 72.0);
    const double inverseRatio = GENERATE (0.0, 0.25, 0.5);
    CAPTURE (kneeDb, inverseRatio);
    const Curve curve { .thresholdDb = -20.0, .inverseRatio = inverseRatio, .kneeDb = kneeDb, .rangeDb = 200.0 };
    const double low = -20.0 - kneeDb / 2.0, high = -20.0 + kneeDb / 2.0, slope = 1.0 - inverseRatio;
    const double h = 1.0e-6;
    // Continuous at both edges, and its slope 0 at the lower edge and 1 - 1/Ratio at the upper.
    CHECK (std::abs (gainReduction (low + h, curve)) <= 1.0e-9);
    CHECK (std::abs (gainReduction (high, curve) - slope * kneeDb / 2.0) <= 1.0e-9);
    CHECK (std::abs ((gainReduction (low + 2.0 * h, curve) - gainReduction (low + h, curve)) / h) <= 1.0e-5);
    CHECK (std::abs ((gainReduction (high, curve) - gainReduction (high - h, curve)) / h - slope) <= 1.0e-5);
    // Never falls as the level rises, across the whole range.
    double previous = 0.0;
    for (double levelDb = -120.0; levelDb <= 60.0; levelDb += 0.125)
    {
        const double reduction = gainReduction (levelDb, curve);
        REQUIRE (reduction >= previous);
        previous = reduction;
    }
}
