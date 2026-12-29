// The EQ display's layers lifted from eq1 (CurvesLayer, HandlesLayer, GhostLayer), over a Band set of any size: eq1's
// tests of them (eq1 at d715e43: tests/plugin/DisplayGhostTest.cpp, DisplayLayersTest.cpp's curve styles,
// DisplayHandlesTest.cpp), plus what a set of 6 Bands draws. Listed in eq1#231.

#include "plugkit/ui/eq/CurvesLayer.h"
#include "plugkit/ui/eq/GhostLayer.h"
#include "plugkit/ui/eq/HandlesLayer.h"
#include "plugkit/ui/display/GridLayer.h"
#include "plugkit/test/EditorHarness.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <optional>
#include <set>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace eq = plugkit::ui::eq;
using eq::DisplayGeometry;

namespace
{
// A display frame over slots Bands as heard, with selected selected.
struct Frame
{
    explicit Frame (int slots = 24) : bands (static_cast<size_t> (slots)), gains (static_cast<size_t> (slots)), hover (static_cast<size_t> (slots)) {}

    std::vector<eq::DisplayBand> bands;
    std::vector<double> gains;
    std::vector<float> hover;
    std::set<int> selected;
    eq::EqFrame frame { .bands = bands, .drawnGains = gains, .selected = selected, .hover = hover };

    eq::DisplayBand& band (int slot) { return bands[static_cast<size_t> (slot - 1)]; }
    void add (int slot, double frequency, double gain, double dynamicRange = 0.0)
    {
        auto& b = band (slot);
        b.eq.inUse = true;
        b.eq.frequency = frequency;
        b.eq.gain = gain;
        b.dynamicRange = dynamicRange;
        gains[static_cast<size_t> (slot - 1)] = gain;
    }
};

std::optional<eq::DynamicRangeHandle> dynamicRangeHandleOf (const std::vector<eq::DynamicRangeHandle>& handles, int slot)
{
    for (const auto& dynamicRangeHandle : handles)
        if (dynamicRangeHandle.slot == slot)
            return dynamicRangeHandle;
    return std::nullopt;
}
} // namespace

TEST_CASE ("The ghost Bell sits at the pointer's Frequency and Gain, at least 12 % of the range from 0 dB and with its peak 60 px inside the top and bottom")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    const float x = geometry.xOf (500.0);
    auto ghost = eq::ghostBell (geometry, { x, geometry.yOf (5.0) });
    CHECK_THAT (ghost.frequency, WithinRel (500.0, 1.0e-4));
    CHECK_THAT (ghost.gain, WithinAbs (5.0, 1.0e-4));
    // Near 0 dB: pushed out to 12 % of the range, on the pointer's side.
    CHECK_THAT (eq::ghostBell (geometry, { x, geometry.yOf (-0.5) }).gain, WithinAbs (-1.44, 1.0e-4));
    CHECK_THAT (eq::ghostBell (geometry, { x, geometry.yOf (0.0) }).gain, WithinAbs (1.44, 1.0e-4));
    // Near the top and bottom: the peak stays 60 px in.
    CHECK_THAT (geometry.yOf (eq::ghostBell (geometry, { x, 5.0f }).gain), WithinAbs (60.0, 1.0e-3));
    CHECK_THAT (geometry.yOf (eq::ghostBell (geometry, { x, 610.0f }).gain), WithinAbs (552.0, 1.0e-3));
}

TEST_CASE ("The ghost's readout: \"850.0 Hz\" below 1 kHz, \"1.25 kHz\", and \"12.5 kHz\" from 10 kHz")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    const auto readout = [&] (double frequency) { return eq::ghostBell (geometry, { geometry.xOf (frequency), 100.0f }).readout; };
    CHECK (readout (850.0) == "850.0 Hz");
    CHECK (readout (1250.0) == "1.25 kHz");
    CHECK (readout (12500.0) == "12.5 kHz");
}

TEST_CASE ("With no Bands the ghost rests at 1 kHz at half the Display Range")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 30 };
    const auto ghost = eq::restingGhost (geometry);
    CHECK_THAT (ghost.frequency, WithinRel (1000.0, 1.0e-4));
    CHECK_THAT (ghost.gain, WithinAbs (15.0, 1.0e-4));
}

TEST_CASE ("Frequency labels within 46 px of the ghost's readout fade to 12 %")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    const auto labels = plugkit::ui::display::gridLabels (geometry);
    const auto ghost = eq::ghostBell (geometry, { geometry.xOf (1100.0), 100.0f });
    const auto faded = eq::fadedForGhost (labels, geometry, ghost);
    REQUIRE (faded.size() == labels.size());
    for (size_t i = 0; i < labels.size(); ++i)
    {
        CAPTURE (labels[i].text);
        const bool near = labels[i].text == "1k";
        CHECK_THAT (faded[i].colour.getFloatAlpha(), WithinAbs (labels[i].colour.getFloatAlpha() * (near ? 0.12f : 1.0f), 0.01));
    }
}

TEST_CASE ("A Band's curve takes its colour from the 24-slot palette by Band Slot, the bypassed palette when Bypassed")
{
    using eq::bandCurveStyle;
    const int slot = GENERATE (1, 7, 13, 24);
    CHECK (bandCurveStyle ({ .slot = slot }).colour == staple::tokens::band[slot - 1]);
    CHECK (bandCurveStyle ({ .slot = slot, .bypassed = true }).colour == staple::tokens::bandBypassed[slot - 1]);
    CHECK (bandCurveStyle ({ .slot = slot, .selected = true, .bypassed = true }).colour == staple::tokens::bandBypassed[slot - 1]);
}

TEST_CASE ("Band curves: others 1 px at 50 % with a 10 % fill, lit on hover; the selected one 1.5 px, full, a 30 % fill and a glow")
{
    using eq::bandCurveStyle;
    const auto other = bandCurveStyle ({ .slot = 3 });
    CHECK_THAT (other.lineWidth, WithinAbs (1.0, 1e-6));
    CHECK_THAT (other.lineAlpha, WithinAbs (0.5, 1e-6));
    CHECK_THAT (other.fillAlpha, WithinAbs (0.1, 1e-6));
    CHECK_THAT (other.glowAlpha, WithinAbs (0.0, 1e-6));

    const auto hovered = bandCurveStyle ({ .slot = 3, .hover = 1.0f });
    CHECK_THAT (hovered.lineWidth, WithinAbs (1.5, 1e-6));
    CHECK_THAT (hovered.lineAlpha, WithinAbs (0.95, 1e-6));
    CHECK_THAT (hovered.fillAlpha, WithinAbs (0.26, 1e-6));
    // Part-way through its fade.
    CHECK_THAT (bandCurveStyle ({ .slot = 3, .hover = 0.5f }).fillAlpha, WithinAbs (0.18, 1e-6));

    const auto selected = bandCurveStyle ({ .slot = 3, .selected = true });
    CHECK_THAT (selected.lineWidth, WithinAbs (1.5, 1e-6));
    CHECK_THAT (selected.lineAlpha, WithinAbs (1.0, 1e-6));
    CHECK_THAT (selected.fillAlpha, WithinAbs (0.3, 1e-6));
    CHECK_THAT (selected.glowAlpha, WithinAbs (0.3, 1e-6));
}

TEST_CASE ("A Bypassed Band's curve: selected, a 50 % line, a 14 % fill and no glow; others at 60 % of their alphas")
{
    using eq::bandCurveStyle;
    const auto selected = bandCurveStyle ({ .slot = 2, .selected = true, .bypassed = true });
    CHECK_THAT (selected.lineAlpha, WithinAbs (0.5, 1e-6));
    CHECK_THAT (selected.fillAlpha, WithinAbs (0.14, 1e-6));
    CHECK_THAT (selected.glowAlpha, WithinAbs (0.0, 1e-6));
    const auto other = bandCurveStyle ({ .slot = 2, .bypassed = true });
    CHECK_THAT (other.lineAlpha, WithinAbs (0.3, 1e-6));
    CHECK_THAT (other.fillAlpha, WithinAbs (0.06, 1e-6));
    CHECK_THAT (eq::dynamicRangeWashAlpha (false, 0.0f), WithinAbs (0.2, 1e-6));
    CHECK_THAT (eq::dynamicRangeWashAlpha (true, 0.0f), WithinAbs (0.1, 1e-6));
}

TEST_CASE ("Under Global Bypass every curve is in its bypassed style at 45 % of its alphas, and the sum at 30 %")
{
    using eq::bandCurveStyle;
    const auto other = bandCurveStyle ({ .slot = 5, .globalBypass = 1.0f });
    CHECK (other.colour == staple::tokens::bandBypassed[4]);
    CHECK_THAT (other.lineAlpha, WithinAbs (0.5 * 0.45, 1e-6));
    CHECK_THAT (other.fillAlpha, WithinAbs (0.1 * 0.45, 1e-6));
    const auto selected = bandCurveStyle ({ .slot = 5, .selected = true, .globalBypass = 1.0f });
    CHECK (selected.colour == staple::tokens::bandBypassed[4]);
    CHECK_THAT (selected.lineAlpha, WithinAbs (0.45, 1e-6));
    CHECK_THAT (selected.fillAlpha, WithinAbs (0.3 * 0.45, 1e-6));
    CHECK_THAT (selected.glowAlpha, WithinAbs (0.0, 1e-6));
    CHECK_THAT (eq::dynamicRangeWashAlpha (false, 1.0f), WithinAbs (0.2 * 0.45, 1e-6));
    CHECK_THAT (eq::sumCurveAlpha (1.0f), WithinAbs (0.3, 1e-6));
    CHECK_THAT (eq::sumCurveAlpha (0.0f), WithinAbs (1.0, 1e-6));

    SECTION ("half-way through its fade, half-way between")
    {
        CHECK_THAT (bandCurveStyle ({ .slot = 5, .globalBypass = 0.5f }).lineAlpha, WithinAbs ((0.5 + 0.225) / 2.0, 1e-6));
        CHECK_THAT (eq::sumCurveAlpha (0.5f), WithinAbs (0.65, 1e-6));
    }
}


TEST_CASE ("A Dynamic Range Handle sits at its Band's Frequency and Heard Gain + Dynamic Range, 26 px below the handle with none, 14 px inside the edges")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    Frame f;
    f.add (1, 1000.0, 3.0, 6.0);
    f.add (2, 200.0, -2.0);
    f.add (3, 5000.0, 10.0, 20.0);
    f.selected = { 2 };
    const auto handles = eq::dynamicRangeHandles (geometry, f.frame);
    REQUIRE (handles.size() == 3);
    CHECK_THAT (dynamicRangeHandleOf (handles, 1)->centre.x, WithinAbs (geometry.xOf (1000.0), 0.01));
    CHECK_THAT (dynamicRangeHandleOf (handles, 1)->centre.y, WithinAbs (geometry.yOf (9.0), 0.01));
    CHECK_THAT (dynamicRangeHandleOf (handles, 2)->centre.y, WithinAbs (geometry.yOf (-2.0) + 26.0f, 0.01));
    CHECK_THAT (dynamicRangeHandleOf (handles, 3)->centre.y, WithinAbs (14.0, 0.01));
}

TEST_CASE ("Dynamic Range Handles show for the selected Band with Gain unless Bypassed, and other Dynamic Bands not under Dynamics Bypass, at 55 % until hovered")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    Frame f;
    f.add (1, 100.0, 0.0);        // selected, no dynamics: shown at full
    f.add (2, 200.0, 0.0, 6.0);   // Dynamic: at 55 %
    f.add (3, 400.0, 0.0, 6.0);   // Dynamic, hovered: full
    f.add (4, 800.0, 0.0, 6.0);   // under Dynamics Bypass: none
    f.band (4).dynamicsBypass = true;
    f.add (5, 1600.0, 0.0);       // not Dynamic: none
    f.selected = { 1 };
    f.hover[2] = 1.0f;
    auto handles = eq::dynamicRangeHandles (geometry, f.frame);
    CHECK (handles.size() == 3);
    CHECK_THAT (dynamicRangeHandleOf (handles, 1)->alpha, WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (dynamicRangeHandleOf (handles, 2)->alpha, WithinAbs (0.55, 1.0e-6));
    CHECK_THAT (dynamicRangeHandleOf (handles, 3)->alpha, WithinAbs (1.0, 1.0e-6));

    // Selection cannot make a bypassed range editable. A bypassed unselected
    // band must also lose its range handle, even when its dynamic range is stored.
    f.selected = { 4 };
    f.band (2).eq.bypass = true;
    handles = eq::dynamicRangeHandles (geometry, f.frame);
    CHECK_FALSE (dynamicRangeHandleOf (handles, 4));
    CHECK_FALSE (dynamicRangeHandleOf (handles, 2));
    f.selected = { 1 };

    // The selected Band Bypassed, or with a Shape without Gain, has none.
    f.band (1).eq.bypass = true;
    CHECK_FALSE (dynamicRangeHandleOf (eq::dynamicRangeHandles (geometry, f.frame), 1));
    f.band (1).eq.bypass = false;
    f.band (1).eq.shape = plugkit::Shape::LowCut;
    CHECK_FALSE (dynamicRangeHandleOf (eq::dynamicRangeHandles (geometry, f.frame), 1));
}

TEST_CASE ("Band handles: 16 px in the Band's colour with a dark 1 px ring; selected 22 px with a 2 px white ring and a 40 % glow; x1.15 on hover and while dragged")
{
    namespace tokens = staple::tokens;
    using eq::handleStyle;
    const auto normal = handleStyle ({ .slot = 4 });
    CHECK (normal.diameter == 16.0f);
    CHECK (normal.fill == tokens::band[3]);
    CHECK (normal.ring == tokens::colour::handleRing);
    CHECK (normal.ringWidth == 1.0f);
    CHECK (normal.glowAlpha == 0.0f);

    const auto selected = handleStyle ({ .slot = 4, .selected = true });
    CHECK (selected.diameter == 22.0f);
    CHECK (selected.ring == juce::Colours::white);
    CHECK (selected.ringWidth == 2.0f);
    CHECK_THAT (selected.glowAlpha, WithinAbs (0.4, 1.0e-6));

    CHECK_THAT (handleStyle ({ .slot = 4, .hover = 1.0f }).diameter, WithinAbs (16.0 * 1.15, 1.0e-4));
    CHECK (handleStyle ({ .slot = 4, .selected = true, .hover = 1.0f }).diameter == 22.0f);
    CHECK_THAT (handleStyle ({ .slot = 4, .selected = true, .dragged = true }).diameter, WithinAbs (22.0 * 1.15, 1.0e-4));
}

TEST_CASE ("A Bypassed handle, and every handle under Global Bypass, is in the bypassed colour at 85 % with no glow; selected, its ring is 60 % white")
{
    namespace tokens = staple::tokens;
    using eq::handleStyle;
    for (const auto state : { eq::HandleState { .slot = 2, .selected = true, .bypassed = true },
                              eq::HandleState { .slot = 2, .selected = true, .globalBypass = 1.0f } })
    {
        const auto style = handleStyle (state);
        CHECK (style.fill == tokens::bandBypassed[1].withAlpha (0.85f));
        CHECK (style.ring == juce::Colours::white.withAlpha (0.6f));
        CHECK (style.diameter == 22.0f);
        CHECK (style.glowAlpha == 0.0f);
    }
    CHECK (handleStyle ({ .slot = 2, .bypassed = true }).ring == tokens::colour::handleRing);
}

TEST_CASE ("The drag readout reads \"Band n\" over Frequency, Gain and Q, Gain left out on Shapes without it")
{
    plugkit::BandSettings band;
    band.frequency = 1000.0;
    band.gain = 3.0;
    band.q = 1.0;
    auto readout = eq::dragReadout (4, band);
    CHECK (readout.title == "Band 4");
    CHECK (readout.value == "1.00 kHz  +3.0 dB  Q 1.00");
    band.shape = plugkit::Shape::HighCut;
    band.frequency = 250.0;
    band.q = 0.71;
    CHECK (eq::dragReadout (12, band).value == "250 Hz  Q 0.71");
}

TEST_CASE ("Range handle edges: the Band's own Gain past the Display Range, 14 px inside the bottom, two selected, alone under Dynamics Bypass, alpha while hovering")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    Frame f;
    f.add (1, 1000.0, 20.0, -10.0);
    f.add (2, 200.0, -11.0);
    f.add (4, 300.0, 20.0);
    f.add (5, 2000.0, 0.0, 6.0);
    f.band (5).dynamicsBypass = true;
    f.add (6, 500.0, 0.0, 6.0);
    f.band (6).eq.inUse = false;
    f.add (7, 700.0, 0.0, 6.0);
    f.band (7).eq.shape = plugkit::Shape::LowCut;
    f.add (8, 4000.0, 0.0, 3.0);
    f.hover[7] = 0.5f;

    SECTION ("a Band selected alone")
    {
        f.selected = { 2 };
        const auto handles = eq::dynamicRangeHandles (geometry, f.frame);
        REQUIRE (handles.size() == 3);
        const auto slot1 = dynamicRangeHandleOf (handles, 1);
        const auto slot2 = dynamicRangeHandleOf (handles, 2);
        const auto slot8 = dynamicRangeHandleOf (handles, 8);
        REQUIRE (slot1);
        REQUIRE (slot2);
        REQUIRE (slot8);
        // Slot 1 sits on its own Heard Gain + Dynamic Range, past the Display Range, not the clamped handle.
        CHECK_THAT (slot1->centre.x, WithinAbs (geometry.xOf (1000.0), 0.01));
        CHECK_THAT (slot1->centre.y, WithinAbs (58.5, 0.01));
        CHECK_THAT (slot1->alpha, WithinAbs (0.55, 1.0e-6));
        // Slot 2: its handle, 26 px below, kept 14 px inside the bottom.
        CHECK_THAT (slot2->centre.y, WithinAbs (598.0, 0.01));
        CHECK_THAT (slot2->alpha, WithinAbs (1.0, 1.0e-6));
        // Slot 8, part way through its hover fade.
        CHECK_THAT (slot8->alpha, WithinAbs (0.775, 1.0e-6));
        CHECK_FALSE (dynamicRangeHandleOf (handles, 4));
        CHECK_FALSE (dynamicRangeHandleOf (handles, 5));
        CHECK_FALSE (dynamicRangeHandleOf (handles, 6));
        CHECK_FALSE (dynamicRangeHandleOf (handles, 7));
    }

    SECTION ("a Band selected alone past the Display Range")
    {
        f.selected = { 4 };
        const auto handles = eq::dynamicRangeHandles (geometry, f.frame);
        const auto slot4 = dynamicRangeHandleOf (handles, 4);
        REQUIRE (slot4);
        // Its clamped handle (at 9), 26 px below.
        CHECK_THAT (slot4->centre.y, WithinAbs (35.0, 0.01));
    }

    SECTION ("two Bands selected")
    {
        f.selected = { 1, 2 };
        const auto handles = eq::dynamicRangeHandles (geometry, f.frame);
        const auto slot1 = dynamicRangeHandleOf (handles, 1);
        REQUIRE (slot1);
        // Slot 1 follows the Dynamic rule, not the alone rule.
        CHECK_THAT (slot1->alpha, WithinAbs (0.55, 1.0e-6));
        CHECK_FALSE (dynamicRangeHandleOf (handles, 2));
    }

    SECTION ("a Band selected alone under Dynamics Bypass")
    {
        f.selected = { 5 };
        CHECK_FALSE (dynamicRangeHandleOf (eq::dynamicRangeHandles (geometry, f.frame), 5));
        f.band (5).dynamicsBypass = false;
        const auto handles = eq::dynamicRangeHandles (geometry, f.frame);
        const auto slot5 = dynamicRangeHandleOf (handles, 5);
        REQUIRE (slot5);
        CHECK_THAT (slot5->centre.y, WithinAbs (157.5, 0.01));
        CHECK_THAT (slot5->alpha, WithinAbs (1.0, 1.0e-6));
    }
}

TEST_CASE ("Range handle edges: a handle's style is the point handle's in its slot's colours, and its hit area 18 x 26")
{
    const auto checkStyle = [&] (const eq::HandleState& state)
    {
        const auto style = eq::handleStyle (state);
        const auto expected = staple::handles::pointStyle ({ .selected = state.selected,
                                                             .bypassed = state.bypassed,
                                                             .hover = state.hover,
                                                             .dragged = state.dragged,
                                                             .globalBypass = state.globalBypass },
                                                           eq::bandColour (state.slot),
                                                           eq::bandBypassedColour (state.slot));
        CAPTURE (state.slot);
        CHECK_THAT (style.diameter, WithinAbs (expected.diameter, 1.0e-6));
        CHECK (style.fill == expected.fill);
        CHECK (style.ring == expected.ring);
        CHECK_THAT (style.ringWidth, WithinAbs (expected.ringWidth, 1.0e-6));
        CHECK_THAT (style.glowAlpha, WithinAbs (expected.glowAlpha, 1.0e-6));
    };
    checkStyle ({ .slot = 3, .selected = true });
    checkStyle ({ .slot = 7, .bypassed = true, .hover = 1.0f });
    checkStyle ({ .slot = 5, .selected = true, .dragged = true });
    checkStyle ({ .slot = 9, .globalBypass = 0.5f });
    checkStyle ({ .slot = 2, .hover = 0.5f });
    CHECK (eq::dynamicRangeHandleArea ({ 100.0f, 200.0f }) == juce::Rectangle<float> (91.0f, 187.0f, 18.0f, 26.0f));
}

TEST_CASE ("A set of 6 Bands: its curves, the sum of those that play, the Band under a point, and its own count in the full message")
{
    const DisplayGeometry geometry { .width = 1000, .height = 500, .rangeDb = 12 };
    Frame f (6);
    f.add (1, 100.0, 6.0);
    f.add (6, 8000.0, -6.0);
    eq::CurveCache cache;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.builds (6) == 1);
    CHECK (cache.builds (3) == 0);
    CHECK (cache.sumBuilds() == 1);
    // Nothing changed: nothing built again.
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.sumBuilds() == 1);
    // A Gain change builds that Band's curve and the sum, not the other's.
    f.band (6).eq.gain = f.gains[5] = -9.0;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (6) == 2);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.sumBuilds() == 2);

    // Under Band 1's boost, at 100 Hz +3 dB, Band 1; under Band 6's cut, Band 6; at 1 kHz, neither.
    CHECK (eq::bandAreaAt (geometry, f.frame, { geometry.xOf (100.0), geometry.yOf (3.0) }) == 1);
    CHECK (eq::bandAreaAt (geometry, f.frame, { geometry.xOf (8000.0), geometry.yOf (-3.0) }) == 6);
    CHECK (eq::bandAreaAt (geometry, f.frame, { geometry.xOf (1000.0), geometry.yOf (3.0) }) == 0);

    // Each paints without the 24-slot palette's size mattering, the full message naming 6.
    staple::SoftShadowCache shadows;
    f.frame.allInUseMessage = true;
    const auto image = harness::paintImage (geometry.width, geometry.height, [&] (juce::Graphics& g) {
        cache.paint (g, f.frame);
        eq::paintHandles (g, geometry, f.frame, shadows, {});
    });
    CHECK (image.getPixelAt (juce::roundToInt (geometry.xOf (100.0)), juce::roundToInt (geometry.yOf (6.0))).getAlpha() > 0);
}

TEST_CASE ("Ghost edges: a label fades only on the readout's row and under 46 px from the ghost")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 12 };
    eq::Ghost ghost;
    ghost.x = 500.0f;
    const auto labelOf = [] (float x, float y, const char* text, juce::Colour colour = juce::Colours::white) {
        plugkit::ui::display::Label label;
        label.text = text;
        label.area = { x, y, 20.0f, 10.0f };
        label.colour = colour;
        return label;
    };
    const auto labels = std::vector<plugkit::ui::display::Label> {
        labelOf (535.9f, 590.0f, "a"),   // centre 545.9, 45.9 px from the ghost
        labelOf (536.0f, 590.0f, "b"),   // centre 546.0, exactly 46 px
        labelOf (444.5f, 590.0f, "c"),   // centre 454.5, 45.5 px, left side
        labelOf (490.0f, 578.0f, "d"),   // bottom 588, the row's top
        labelOf (490.0f, 578.5f, "e"),   // bottom 588.5, just on the row
        labelOf (490.0f, 602.0f, "f"),   // top 602, the row's bottom
        labelOf (490.0f, 300.0f, "g")     // nowhere near the row
    };
    const auto faded = eq::fadedForGhost (labels, geometry, ghost);
    REQUIRE (faded.size() == labels.size());
    const bool expectedFaded[7] { true, false, true, false, true, false, false };
    for (size_t i = 0; i < labels.size(); ++i)
    {
        CAPTURE (labels[i].text);
        CHECK_THAT (faded[i].colour.getFloatAlpha(), WithinAbs (expectedFaded[i] ? 0.12f : 1.0f, 0.01));
        CHECK (faded[i].text == labels[i].text);
        CHECK (faded[i].area == labels[i].area);
    }

    // A label at half alpha fades to half of 12 %.
    const auto half = labelOf (535.9f, 590.0f, "a", juce::Colours::white.withAlpha (0.5f));
    const auto halfAlpha = eq::fadedForGhost (std::vector<plugkit::ui::display::Label> { half }, geometry, ghost);
    CHECK_THAT (halfAlpha.front().colour.getFloatAlpha(), WithinAbs (0.06f, 0.01));
}

TEST_CASE ("Ghost edges: the 12 % floor follows the Display Range, and on a short display the 60 px peak clearance wins")
{
    const DisplayGeometry geometry { .width = 1134, .height = 612, .rangeDb = 30 };
    CHECK_THAT (eq::ghostBell (geometry, { 500.0f, geometry.yOf (-1.0) }).gain, WithinAbs (-3.6, 1.0e-4));
    CHECK_THAT (eq::ghostBell (geometry, { 500.0f, geometry.yOf (4.0) }).gain, WithinAbs (4.0, 1.0e-4));

    const DisplayGeometry shortDisplay { .width = 1134, .height = 130, .rangeDb = 12 };
    CHECK_THAT (eq::ghostBell (shortDisplay, { 500.0f, 65.0f }).gain, WithinAbs (1.0714286, 1.0e-5));
    CHECK_THAT (eq::ghostBell (shortDisplay, { 500.0f, 70.0f }).gain, WithinAbs (-1.0714286, 1.0e-5));
    CHECK_THAT (eq::ghostBell (shortDisplay, { 500.0f, 0.0f }).gain, WithinAbs (1.0714286, 1.0e-5));
    CHECK_THAT (shortDisplay.yOf (eq::ghostBell (shortDisplay, { 500.0f, 65.0f }).gain), WithinAbs (60.0, 1.0e-3));
    CHECK_THAT (eq::restingGhost (shortDisplay).gain, WithinAbs (1.0714286, 1.0e-5));
}

TEST_CASE ("EQ frame helpers: Shapes with Gain, a Dynamic Band, a silent Band, colours past 24")
{
    // Bell, Low Shelf, High Shelf, Tilt Shelf and Flat Tilt have a Gain; the rest do not.
    static const std::array<plugkit::Shape, 10> shapes { plugkit::Shape::Bell, plugkit::Shape::LowShelf,
        plugkit::Shape::LowCut, plugkit::Shape::HighShelf, plugkit::Shape::HighCut, plugkit::Shape::Notch,
        plugkit::Shape::BandPass, plugkit::Shape::TiltShelf, plugkit::Shape::FlatTilt, plugkit::Shape::AllPass };
    const std::array<bool, 10> withGain { true, true, false, true, false, false, false, true, true, false };
    for (size_t i = 0; i < shapes.size(); ++i)
    {
        CAPTURE (i);
        CHECK (plugkit::hasGain (shapes[i]) == withGain[i]);
        CHECK (plugkit::hasDynamics (shapes[i]) == withGain[i]);
    }

    // A Dynamic Band: one with Gain and a non-zero Dynamic Range.
    eq::DisplayBand band {};
    band.eq.shape = plugkit::Shape::Bell;
    band.dynamicRange = 6.0;
    CHECK (eq::isDynamic (band));
    band.dynamicRange = -3.0;
    CHECK (eq::isDynamic (band));
    band.dynamicRange = 0.0;
    CHECK_FALSE (eq::isDynamic (band));
    band.eq.shape = plugkit::Shape::LowCut;
    band.dynamicRange = 6.0;
    CHECK_FALSE (eq::isDynamic (band));
    band.eq.shape = plugkit::Shape::FlatTilt;
    CHECK (eq::isDynamic (band));

    // Silent: Bypassed, or a Side Band on mono.
    Frame f (3);
    f.band (1).eq.bypass = true;
    CHECK (f.frame.silent (1));
    f.band (1).eq.bypass = false;
    CHECK_FALSE (f.frame.silent (1)); // out of use, not Bypassed
    f.band (2).eq.placement = plugkit::StereoPlacement::Side;
    CHECK_FALSE (f.frame.silent (2));
    f.frame.mono = true;
    CHECK (f.frame.silent (2));
    f.band (3).eq.placement = plugkit::StereoPlacement::Mid;
    CHECK_FALSE (f.frame.silent (3));
    CHECK (f.frame.slots() == 3);

    // Colours by Band Slot, wrapping past the palette's 24 entries.
    const std::array<int, 4> slots { 1, 24, 25, 30 };
    const std::array<int, 4> paletteIndexes { 0, 23, 0, 5 };
    for (size_t i = 0; i < slots.size(); ++i)
    {
        CAPTURE (slots[i]);
        CHECK (eq::bandColour (slots[i]) == staple::tokens::band[paletteIndexes[i]]);
        CHECK (eq::bandBypassedColour (slots[i]) == staple::tokens::bandBypassed[paletteIndexes[i]]);
    }
}

TEST_CASE ("EQ frame helpers: a handle's place and a Band's response")
{
    const DisplayGeometry geometry { .width = 1000, .height = 500, .rangeDb = 12 };
    REQUIRE (geometry.yOf (0.0) == 250.0f);
    REQUIRE (geometry.yOf (6.0) == 129.5f);
    REQUIRE (geometry.yOf (12.0) == 9.0f);
    REQUIRE (geometry.yOf (-12.0) == 491.0f);

    // A Gain held to the Display Range; a Shape without Gain on the 0 dB line.
    plugkit::BandSettings bell;
    bell.shape = plugkit::Shape::Bell;
    bell.frequency = 1000.0;
    bell.gain = 6.0;
    const auto handle = eq::handleOf (geometry, bell);
    CHECK (handle.x == geometry.xOf (1000.0));
    CHECK (handle.y == 129.5f);
    bell.gain = 20.0;
    CHECK (eq::handleOf (geometry, bell).y == 9.0f);
    bell.gain = -20.0;
    CHECK (eq::handleOf (geometry, bell).y == 491.0f);
    bell.shape = plugkit::Shape::LowCut;
    bell.gain = 6.0;
    CHECK (eq::handleOf (geometry, bell).y == 250.0f);
    bell.shape = plugkit::Shape::Notch;
    bell.gain = -9.0;
    CHECK (eq::handleOf (geometry, bell).y == 250.0f);
    const DisplayGeometry wider { .width = 1000, .height = 500, .rangeDb = 24 };
    bell.shape = plugkit::Shape::Bell;
    bell.gain = 20.0;
    CHECK (eq::handleOf (wider, bell).y == wider.yOf (20.0));

    // The array form of the response equals the single form at each Frequency.
    const std::array<double, 5> frequencies { 20.0, 100.0, 1000.0, 5000.0, 20000.0 };
    plugkit::BandSettings bellResponse;
    bellResponse.shape = plugkit::Shape::Bell;
    bellResponse.frequency = 1000.0;
    bellResponse.gain = 6.0;
    bellResponse.q = 1.0;
    double dbs[5];
    plugkit::bandResponseDb (bellResponse, frequencies.data(), dbs, 5, 48000.0);
    for (size_t i = 0; i < frequencies.size(); ++i)
        CHECK (dbs[i] == plugkit::bandResponseDb (bellResponse, frequencies[i], 48000.0));

    // A Cut and a Notch do not read their Gain.
    plugkit::BandSettings lowCut;
    lowCut.shape = plugkit::Shape::LowCut;
    lowCut.frequency = 1000.0;
    lowCut.gain = 12.0;
    const auto lowCutGain12 = plugkit::bandResponseDb (lowCut, 1000.0, 48000.0);
    lowCut.gain = 0.0;
    CHECK (lowCutGain12 == plugkit::bandResponseDb (lowCut, 1000.0, 48000.0));
    plugkit::BandSettings notch;
    notch.shape = plugkit::Shape::Notch;
    notch.frequency = 1000.0;
    notch.gain = 12.0;
    const auto notchGain12 = plugkit::bandResponseDb (notch, 1000.0, 48000.0);
    notch.gain = 0.0;
    CHECK (notchGain12 == plugkit::bandResponseDb (notch, 1000.0, 48000.0));

    // A Bell's Live Gain is held to +/- 30 dB.
    plugkit::BandSettings gain30;
    gain30.shape = plugkit::Shape::Bell;
    gain30.frequency = 1000.0;
    gain30.gain = 40.0;
    const auto as40 = plugkit::bandResponseDb (gain30, 1000.0, 48000.0);
    gain30.gain = 30.0;
    CHECK (as40 == plugkit::bandResponseDb (gain30, 1000.0, 48000.0));
    gain30.gain = -40.0;
    const auto neg40 = plugkit::bandResponseDb (gain30, 1000.0, 48000.0);
    gain30.gain = -30.0;
    CHECK (neg40 == plugkit::bandResponseDb (gain30, 1000.0, 48000.0));

    // In use and Bypassed read the same: the response has no opinion of either.
    plugkit::BandSettings inUseFalse;
    inUseFalse.shape = plugkit::Shape::Bell;
    inUseFalse.frequency = 1000.0;
    inUseFalse.gain = 6.0;
    inUseFalse.q = 1.0;
    inUseFalse.inUse = false;
    inUseFalse.bypass = true;
    const auto asBypassed = plugkit::bandResponseDb (inUseFalse, 1000.0, 48000.0);
    inUseFalse.inUse = true;
    inUseFalse.bypass = false;
    CHECK (asBypassed == plugkit::bandResponseDb (inUseFalse, 1000.0, 48000.0));

    // A Bell at its Frequency reads its Gain there.
    plugkit::BandSettings gain6;
    gain6.shape = plugkit::Shape::Bell;
    gain6.frequency = 1000.0;
    gain6.gain = 6.0;
    gain6.q = 1.0;
    CHECK_THAT (plugkit::bandResponseDb (gain6, 1000.0, 48000.0), WithinAbs (6.0, 0.05));
}

TEST_CASE ("Curve cache edges: a Band is built again only for its drawn Gain, Q, sample rate or geometry; mono and use change only the sum and generation")
{
    const DisplayGeometry geometry { .width = 1000, .height = 500, .rangeDb = 12 };
    Frame f (4);
    eq::CurveCache cache;
    f.add (1, 1000.0, 6.0);
    f.add (2, 200.0, -6.0);
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.builds (2) == 1);
    CHECK (cache.sumBuilds() == 1);
    CHECK (cache.generation() == 1);
    // Hover, selection and Global Bypass build nothing.
    f.hover[0] = 1.0f;
    f.selected = { 1 };
    f.frame.globalBypass = 0.5f;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.builds (2) == 1);
    CHECK (cache.sumBuilds() == 1);
    CHECK (cache.generation() == 1);
    // A Live Gain that leaves the drawn Gain alone builds nothing.
    f.band (1).eq.gain = 9.0;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 1);
    CHECK (cache.builds (2) == 1);
    CHECK (cache.sumBuilds() == 1);
    CHECK (cache.generation() == 1);
    // A Q change builds that Band and the sum.
    f.band (1).eq.q = 2.0;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 2);
    CHECK (cache.builds (2) == 1);
    CHECK (cache.sumBuilds() == 2);
    CHECK (cache.generation() == 2);
    // A sample-rate change builds every in-use Band and the sum.
    f.frame.sampleRate = 96000.0;
    cache.update (geometry, f.frame);
    CHECK (cache.builds (1) == 3);
    CHECK (cache.builds (2) == 2);
    CHECK (cache.sumBuilds() == 3);
    CHECK (cache.generation() == 3);
    // A geometry change builds every in-use Band and the sum.
    const DisplayGeometry tall { .width = 1000, .height = 600, .rangeDb = 12 };
    cache.update (tall, f.frame);
    CHECK (cache.builds (1) == 4);
    CHECK (cache.builds (2) == 3);
    CHECK (cache.sumBuilds() == 4);
    CHECK (cache.generation() == 4);
    // Placement is part of a Band's settings: that Band is rebuilt and the sum with it.
    f.band (2).eq.placement = plugkit::StereoPlacement::Side;
    cache.update (tall, f.frame);
    CHECK (cache.builds (1) == 4);
    CHECK (cache.builds (2) == 4);
    CHECK (cache.sumBuilds() == 5);
    CHECK (cache.generation() == 5);
    // Mono: Side Band 2 stops playing, so the sum is rebuilt and generation counts, with no Band built again.
    f.frame.mono = true;
    cache.update (tall, f.frame);
    CHECK (cache.builds (1) == 4);
    CHECK (cache.builds (2) == 4);
    CHECK (cache.sumBuilds() == 6);
    CHECK (cache.generation() == 6);
    // Taking Band 2 out of use leaves the sum alone (it was already silent) but generation still counts it.
    f.band (2).eq.inUse = false;
    cache.update (tall, f.frame);
    CHECK (cache.builds (1) == 4);
    CHECK (cache.builds (2) == 4);
    CHECK (cache.sumBuilds() == 6);
    CHECK (cache.generation() == 7);
    // Nothing changed again: nothing is built and generation stays.
    cache.update (tall, f.frame);
    CHECK (cache.builds (1) == 4);
    CHECK (cache.builds (2) == 4);
    CHECK (cache.sumBuilds() == 6);
    CHECK (cache.generation() == 7);
}

TEST_CASE ("Curve cache edges: the Band under a point takes its drawn Gain, skips small and unused curves, and the one nearest 0 dB wins")
{
    const DisplayGeometry g { .width = 1000, .height = 500, .rangeDb = 12 };
    Frame f (3);
    const float x = g.xOf (1000.0);
    const auto under = [&] (double db) { return eq::bandAreaAt (g, f.frame, { x, g.yOf (db) }); };
    f.add (1, 1000.0, 0.0);
    f.gains[0] = 6.0;
    CHECK (under (3.0) == 1);
    CHECK (under (6.2) == 1);
    CHECK (under (6.5) == 0);
    CHECK (under (-0.2) == 1);
    CHECK (under (-0.5) == 0);
    f.add (2, 1000.0, 3.0);
    CHECK (under (1.0) == 2);
    CHECK (under (4.5) == 1);
    f.band (2).eq.inUse = false;
    CHECK (under (1.0) == 1);
    f.band (1).eq.inUse = false;
    f.add (3, 1000.0, 0.3);
    CHECK (under (0.1) == 0);
    f.gains[2] = 0.5;
    CHECK (under (0.1) == 3);
    f.band (3).eq.inUse = false;
    f.add (2, 1000.0, -6.0);
    CHECK (under (-3.0) == 2);
    CHECK (under (-6.5) == 0);
    CHECK (under (0.2) == 2);
    CHECK (under (0.5) == 0);
}
