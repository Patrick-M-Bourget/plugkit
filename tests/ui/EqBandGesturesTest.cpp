// The EQ display's gestures: the arrow-key nudge, the wheel's Q scale, Spectrum Grab and its drag, and the Dynamic
// Range drag, over the same fixture EqBandEditingTest.cpp uses.

#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "EqBands.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace eq = plugkit::ui::eq;

namespace
{
using eqtest::BandsProcessor;
using eqtest::slots;

struct Host
{
    juce::ScopedJuceInitialiser_GUI juce;
    BandsProcessor processor;
    plugkit::ui::EditHistory history { processor };
    eq::BandParameters parameters { processor.state, slots,
                                    eqtest::bandId,
                                    { { "threshold", -30.0 } } };
    eq::BandEditing editing { parameters, history };

    Host() { parameters.setFixed (1, eqtest::lowCutBand()); }
};
} // namespace

TEST_CASE ("BandEditing gestures: the arrow keys move Bands together by semitones and heard dB; the wheel scales Q in its range")
{
    Host host;
    REQUIRE (host.editing.add (1000.0, 0.0) == 2);
    REQUIRE (host.editing.add (20000.0, 25.0) == 3);
    const int u = host.history.undoSteps();

    host.editing.nudge ({ 2 }, 7.0, 0.0);
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (1498.307, 1.0e-4));

    // Band 3 stops at the top of its range, so Band 2 only goes x1.5; and the Gain stop is Band 3's 30, so Band 2 reads 5.
    host.editing.nudge ({ 2, 3 }, 12.0, 10.0);
    CHECK_THAT (host.editing.band (3).eq.frequency, WithinRel (30000.0, 1.0e-4));
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (2247.461, 1.0e-4));
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (5.0, 1.0e-3));
    CHECK (host.history.undoSteps() == u + 2);
    host.history.undo();
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (1498.307, 1.0e-4));
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (host.editing.band (3).eq.frequency, WithinRel (20000.0, 1.0e-4));
    CHECK_THAT (host.editing.band (3).eq.gain, WithinAbs (25.0, 1.0e-3));

    // A Band without a Gain does not hold the others.
    host.editing.setShape (3, plugkit::Shape::LowCut);
    host.editing.nudge ({ 2, 3 }, 0.0, 10.0);
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (10.0, 1.0e-3));
    CHECK_THAT (host.editing.band (3).eq.gain, WithinAbs (25.0, 1.0e-3));

    // 3 heard dB is 6 stored at half Gain Scale, added to the 10 already stored.
    host.parameters.gainScale = [] { return 0.5; };
    host.editing.nudge ({ 2 }, 0.0, 3.0);
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (16.0, 1.0e-3));

    host.editing.scaleQ (2, 2.0);
    CHECK_THAT (host.editing.band (2).eq.q, WithinRel (2.0, 1.0e-4));
    host.editing.scaleQ (2, 100.0);
    CHECK_THAT (host.editing.band (2).eq.q, WithinRel (40.0, 1.0e-4));

    const int qu = host.history.undoSteps();
    host.editing.scaleQ ({ 2, 3 }, 0.5);
    CHECK_THAT (host.editing.band (2).eq.q, WithinRel (20.0, 1.0e-4));
    CHECK_THAT (host.editing.band (3).eq.q, WithinRel (0.5, 1.0e-4));
    CHECK (host.history.undoSteps() == qu + 1);
    host.history.undo();
    CHECK_THAT (host.editing.band (2).eq.q, WithinRel (40.0, 1.0e-4));
    CHECK_THAT (host.editing.band (3).eq.q, WithinRel (1.0, 1.0e-4));

    // Band 1 has no Q parameter to write.
    const int qs = host.history.undoSteps();
    host.editing.scaleQ (1, 2.0);
    CHECK_THAT (host.editing.band (1).eq.q, WithinRel (0.7, 1.0e-4));
    CHECK (host.history.undoSteps() == qs);
}

TEST_CASE ("BandEditing gestures: Spectrum Grab is one undo step with its drag; the Dynamic Range drag rounds to 0.5 dB as heard")
{
    Host host;
    const int u = host.history.undoSteps();

    const auto grabbed = host.editing.grab (700.0);
    REQUIRE (grabbed == 2);
    CHECK (host.editing.band (2).eq.inUse);
    CHECK (host.editing.band (2).eq.shape == plugkit::Shape::Bell);
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (700.0, 1.0e-4));
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (0.0, 1.0e-3));
    CHECK (host.history.isEditing());

    host.editing.dragBy (1.0, 5.0);
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (5.0, 1.0e-3));

    host.editing.endDrag();
    CHECK_FALSE (host.history.isEditing());
    CHECK (host.history.undoSteps() == u + 1);

    host.history.undo();
    CHECK_FALSE (host.editing.band (2).eq.inUse);
    CHECK (host.editing.freeSlots() == 5);

    REQUIRE (host.editing.add (800.0, 4.0) == 2);
    REQUIRE (host.editing.add (1000.0, 0.0) == 3);
    REQUIRE (host.editing.add (1500.0, 0.0) == 4);
    REQUIRE (host.editing.add (2000.0, 0.0) == 5);
    REQUIRE (host.editing.add (2500.0, 0.0) == 6);
    CHECK (host.editing.isFull());

    const int fu = host.history.undoSteps();
    CHECK_FALSE (host.editing.grab (100.0).has_value());
    CHECK_FALSE (host.history.isEditing());
    CHECK (host.history.undoSteps() == fu);

    host.editing.dragDynamicRangeTo (10.0); // before any begin: nothing to do
    CHECK_FALSE (host.history.isEditing());
    CHECK (host.history.undoSteps() == fu);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (0.0, 1.0e-3));

    host.editing.beginDynamicRangeDrag (2);
    CHECK (host.history.isEditing());
    host.editing.dragDynamicRangeTo (10.3);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (6.5, 1.0e-3));
    host.editing.dragDynamicRangeTo (10.2);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (6.0, 1.0e-3));
    host.editing.dragDynamicRangeTo (50.0);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (30.0, 1.0e-3));
    host.editing.endDynamicRangeDrag();
    CHECK (host.history.undoSteps() == fu + 1);
    host.history.undo();
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (0.0, 1.0e-3));

    // 5.1 heard at half Gain Scale is 10.2 stored, minus the 4 already stored: 6.2, rounded to 6.0.
    host.parameters.gainScale = [] { return 0.5; };
    host.editing.beginDynamicRangeDrag (2);
    host.editing.dragDynamicRangeTo (5.1);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (6.0, 1.0e-3));
    // Below 1 % Gain Scale nothing is heard to follow.
    host.parameters.gainScale = [] { return 0.005; };
    host.editing.dragDynamicRangeTo (5.1);
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (6.0, 1.0e-3));
    host.editing.endDynamicRangeDrag();

    // Band 1 has no Dynamic Range parameter: begin does not start a drag.
    const int bu = host.history.undoSteps();
    host.editing.beginDynamicRangeDrag (1);
    CHECK_FALSE (host.history.isEditing());
    host.editing.dragDynamicRangeTo (10.0);
    host.editing.endDynamicRangeDrag();
    CHECK (host.history.undoSteps() == bu);
}
