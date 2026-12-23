// New in plugkit, with the Key Meter and the Duck band lifted from delay1 (delay1 at 81e7f1b): the meter against
// plugkit's test editor (TestProcessor.h), its Threshold standing in for Gate Threshold and its Phase Invert for
// whether the Gate is on, as delay1's own tests check its meter against its Gate (delay1's tests/plugin/BodyTest.cpp);
// and the band from a key binned as a view bins it.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/DuckBand.h"
#include "plugkit/ui/InputHistory.h"
#include "plugkit/ui/KeyMeter.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using plugkit::ui::DuckBand;
using plugkit::ui::InputHistory;
using plugkit::ui::KeyMeter;

namespace
{
namespace colour = staple::tokens::colour;

// The test editor with a Key Meter in it, 54 by 380 px as delay1 lays its own out: on Threshold, the Gate on while
// Phase Invert is, the key the Sidechain while sidechain says.
struct Editor : harness::OpenEditor<TestProcessor>
{
    Editor()
    {
        meter = std::make_unique<KeyMeter> (
            parameter (TestProcessor::thresholdId), [this] { return value (TestProcessor::invertId) > 0.5f; }, [this] { return sidechain; });
        editor->addAndMakeVisible (*meter);
        meter->setBounds (20, 20, 54, 380);
    }

    ~Editor()
    {
        editor->removeChildComponent (meter.get());
        meter.reset();
    }

    void gate (bool on) { set (TestProcessor::invertId, on ? 1.0f : 0.0f); }
    int undoSteps() { return processor.editHistory().undoSteps(); }

    std::unique_ptr<KeyMeter> meter;
    bool sidechain = false;
};

// A press on target at from (in its own pixels), a drag by delta, held with mods, and a release; clicks 2 for a
// double-click's second press.
void drag (juce::Component& target, juce::Point<float> from, juce::Point<float> delta, juce::ModifierKeys mods = {}, int clicks = 1)
{
    const auto held = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
    target.mouseDown (harness::mouseEvent (target, from, held, from, clicks));
    if (! delta.isOrigin())
        target.mouseDrag (harness::mouseEvent (target, from + delta, held, from, clicks));
    target.mouseUp (harness::mouseEvent (target, from + delta, mods, from, clicks));
}

// The component as drawn on the window's ground, at 1x.
juce::Image render (juce::Component& c)
{
    return harness::paintImage (c.getWidth(), c.getHeight(), [&c] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        c.paintEntireComponent (g, true);
    });
}

bool near (juce::Colour pixel, juce::Colour colour, int tolerance = 24)
{
    return std::abs (pixel.getRed() - colour.getRed()) <= tolerance && std::abs (pixel.getGreen() - colour.getGreen()) <= tolerance
           && std::abs (pixel.getBlue() - colour.getBlue()) <= tolerance;
}

// Whether a pixel is red: Gate Threshold's line, or the Duck band, over the dark ground.
bool reddish (juce::Colour pixel) { return pixel.getRed() > pixel.getGreen() + 60 && pixel.getRed() > pixel.getBlue() + 40; }

// How many pixels of area are red.
int redPixels (const juce::Image& image, juce::Rectangle<int> area)
{
    int n = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (reddish (image.getPixelAt (x, y)))
                ++n;
    return n;
}

// The bar's colour over the meter's track on the window's ground.
juce::Colour onTrack (juce::Colour bar) { return colour::bg0.overlaidWith (colour::meterTrack).overlaidWith (bar); }

// How many pixels of area are brighter than the window's ground: drawn text.
int litPixels (const juce::Image& image, juce::Rectangle<int> area)
{
    int lit = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (image.getPixelAt (x, y).getBrightness() > 0.3f)
                ++lit;
    return lit;
}

} // namespace

TEST_CASE ("The Key Meter's scale runs 0 to -60 dBFS, labelled at its left every 20 dB, with its bar right of the labels")
{
    CHECK (KeyMeter::position (0.0) == 1.0);
    CHECK (KeyMeter::position (-60.0) == 0.0);
    CHECK_THAT (KeyMeter::position (-20.0), WithinAbs (2.0 / 3.0, 1.0e-12));
    CHECK_THAT (KeyMeter::position (-45.0), WithinAbs (0.25, 1.0e-12));
    // Held at the ends.
    CHECK (KeyMeter::position (-90.0) == 0.0);
    CHECK (KeyMeter::position (6.0) == 1.0);

    Editor host;
    host.settle();
    auto& meter = *host.meter;
    const auto bar = meter.barArea();
    // 4 px clear at the top and bottom; the bar 14 px wide, centred in what the scale leaves.
    CHECK (bar.getY() == 4.0f);
    CHECK (bar.getBottom() == static_cast<float> (meter.getHeight() - 4));
    CHECK (bar.getWidth() == KeyMeter::barWidth);
    CHECK (bar.getCentreX() == (static_cast<float> (KeyMeter::scaleWidth) + static_cast<float> (meter.getWidth())) / 2.0f);

    const auto image = render (meter);
    // A label at each of 0, -20, -40 and -60, and none between them.
    for (const int db : { 0, -20, -40, -60 })
    {
        const int y = juce::roundToInt (bar.getBottom() - static_cast<float> (KeyMeter::position (db)) * bar.getHeight());
        CHECK (litPixels (image, { 0, y - 5, KeyMeter::scaleWidth, 10 }) > 5);
    }
    const int between = juce::roundToInt (bar.getBottom() - static_cast<float> (KeyMeter::position (-10.0)) * bar.getHeight());
    CHECK (litPixels (image, { 0, between - 3, KeyMeter::scaleWidth, 6 }) == 0);
}

TEST_CASE ("The Key Meter rises at once to the key's level and falls at 20 dB/s, repainting only when its bar moves")
{
    Editor host;
    host.settle();
    auto& meter = *host.meter;
    CHECK (meter.shownDb() <= -60.0);
    CHECK_FALSE (meter.isMoving());

    auto& repaints = harness::countRepaintsOf (meter);
    meter.update (-12.0, 1.0 / 60.0);
    CHECK (meter.shownDb() == -12.0);
    CHECK (meter.isMoving());
    CHECK (repaints.count > 0);
    // Half a second of silence: 10 dB lower.
    meter.update (plugkit::levelFloorDb, 0.5);
    CHECK_THAT (meter.shownDb(), WithinAbs (-22.0, 1.0e-9));
    // A quieter key than what it shows: it keeps falling, no lower than the key.
    meter.update (-24.0, 0.5);
    CHECK_THAT (meter.shownDb(), WithinAbs (-24.0, 1.0e-9));
    // Down to silence, after which it no longer moves, and silence repaints nothing.
    meter.update (plugkit::levelFloorDb, 10.0);
    CHECK_FALSE (meter.isMoving());
    const int before = repaints.count;
    meter.update (plugkit::levelFloorDb, 1.0 / 60.0);
    meter.update (plugkit::levelFloorDb, 1.0 / 60.0);
    CHECK (repaints.count == before);
    meter.setCachedComponentImage (nullptr);

    // The bar, as tall as the level it shows.
    meter.update (-30.0, 1.0 / 60.0);
    const auto bar = meter.barArea();
    const auto image = render (meter);
    const int x = juce::roundToInt (bar.getCentreX());
    CHECK (near (image.getPixelAt (x, juce::roundToInt (bar.getBottom() - bar.getHeight() * 0.4f)), onTrack (colour::text3), 6));
    CHECK (near (image.getPixelAt (x, juce::roundToInt (bar.getBottom() - bar.getHeight() * 0.6f)), colour::bg0.overlaidWith (colour::meterTrack), 6));
}

TEST_CASE ("The Key Meter's bar is teal while the key is the Sidechain, and it repaints when the key changes")
{
    Editor host;
    host.settle();
    auto& meter = *host.meter;
    meter.update (-6.0, 1.0 / 60.0);
    const auto bar = meter.barArea();
    const auto at = bar.getCentre().roundToInt();
    CHECK (near (render (meter).getPixelAt (at.x, at.y), onTrack (colour::text3), 6));

    auto& repaints = harness::countRepaintsOf (meter);
    host.sidechain = true;
    meter.update (-6.0, 0.0);
    CHECK (repaints.count > 0);
    meter.setCachedComponentImage (nullptr);
    const auto teal = render (meter).getPixelAt (at.x, at.y);
    CHECK (near (teal, onTrack (colour::anSc.withAlpha (0.85f)), 6));
    CHECK_FALSE (near (teal, onTrack (colour::text3), 6));
}

TEST_CASE ("The Key Meter shows Gate Threshold as a red line only while the Gate is on, and only the line takes the mouse")
{
    Editor host;
    host.settle();
    auto& meter = *host.meter;
    const auto bar = meter.barArea();
    CHECK_FALSE (meter.thresholdY().has_value());
    const int third = juce::roundToInt (bar.getBottom() - bar.getHeight() / 3.0f);
    const juce::Rectangle<int> row { 0, third - 3, meter.getWidth(), 6 };
    CHECK (redPixels (render (meter), row) == 0);
    // Nothing takes a press while the Gate is off.
    CHECK_FALSE (meter.hitTest (juce::roundToInt (bar.getCentreX()), third));

    auto& repaints = harness::countRepaintsOf (meter);
    host.gate (true);
    host.settle();
    meter.update (plugkit::levelFloorDb, 1.0 / 60.0);
    CHECK (repaints.count > 0);
    meter.setCachedComponentImage (nullptr);
    REQUIRE (meter.thresholdY().has_value());
    // -40 dBFS on the meter's 60 dB scale: a third of the way up.
    CHECK_THAT (*meter.thresholdY(), WithinAbs (bar.getBottom() - bar.getHeight() / 3.0f, 0.01));
    const auto image = render (meter);
    // Across the bar and 6 px past each side.
    CHECK (redPixels (image, row) >= static_cast<int> (bar.getWidth()) + 12);
    CHECK (reddish (image.getPixelAt (juce::roundToInt (bar.getX() - 4.0f), third)));
    CHECK (reddish (image.getPixelAt (juce::roundToInt (bar.getRight() + 4.0f), third)));
    CHECK_FALSE (reddish (image.getPixelAt (juce::roundToInt (bar.getCentreX()), third + 4)));
    // Its pointer right of the line, 7 px wide: in full where the meter is wide enough for it.
    meter.setSize (70, meter.getHeight());
    const auto wide = meter.barArea();
    const auto widened = render (meter);
    CHECK (reddish (widened.getPixelAt (juce::roundToInt (wide.getRight() + 11.0f), third)));
    CHECK (reddish (widened.getPixelAt (juce::roundToInt (wide.getRight() + 11.0f), third + 3)));
    CHECK_FALSE (reddish (widened.getPixelAt (juce::roundToInt (wide.getRight() + 8.0f), third + 4)));
    meter.setSize (54, meter.getHeight());

    CHECK (meter.hitTest (juce::roundToInt (bar.getCentreX()), third));
    CHECK (meter.hitTest (juce::roundToInt (bar.getCentreX()), third + 5));
    CHECK_FALSE (meter.hitTest (juce::roundToInt (bar.getCentreX()), third + 20));

    // The line follows the parameter, from wherever it is set.
    host.set (TestProcessor::thresholdId, -10.0f);
    host.settle();
    CHECK_THAT (*meter.thresholdY(), WithinAbs (bar.getBottom() - bar.getHeight() * 5.0f / 6.0f, 0.01));
    host.gate (false);
    host.settle();
    CHECK_FALSE (meter.thresholdY().has_value());
}

TEST_CASE ("Dragging the Key Meter's Gate Threshold line moves it by the scale's dB per pixel, one undo step; Shift a quarter as far")
{
    Editor host;
    host.gate (true);
    host.settle();
    auto& meter = *host.meter;
    REQUIRE (meter.thresholdY().has_value());
    const auto bar = meter.barArea();
    const juce::Point<float> from { bar.getCentreX(), *meter.thresholdY() };

    int steps = host.undoSteps();
    drag (meter, from, { 0.0f, -bar.getHeight() / 6.0f }); // 10 dB up
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-30.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);
    CHECK_FALSE (meter.isDragging());

    steps = host.undoSteps();
    const juce::Point<float> now { bar.getCentreX(), *meter.thresholdY() };
    drag (meter, now, { 0.0f, bar.getHeight() / 6.0f }, juce::ModifierKeys::shiftModifier); // 2.5 dB down
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-32.5, 0.01));
    CHECK (host.undoSteps() == steps + 1);

    // It stops at the parameter's ends.
    drag (meter, { bar.getCentreX(), *meter.thresholdY() }, { 0.0f, -bar.getHeight() * 2.0f });
    CHECK (host.value (TestProcessor::thresholdId) == 0.0f);
}

TEST_CASE ("A double-click on the Key Meter's Gate Threshold line sets it back to its default")
{
    Editor host;
    host.gate (true);
    host.set (TestProcessor::thresholdId, -12.0f);
    host.settle();
    auto& meter = *host.meter;
    const juce::Point<float> at { meter.barArea().getCentreX(), *meter.thresholdY() };
    const auto popup = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
    meter.mouseDown (harness::mouseEvent (meter, at, popup, at));
    meter.mouseDrag (harness::mouseEvent (meter, at.translated (0, 15), popup, at));
    meter.mouseUp (harness::mouseEvent (meter, at, {}, at));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-12.0, 0.01));
    meter.mouseDoubleClick (harness::mouseEvent (meter, at, popup, at, 2));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-12.0, 0.01));
    drag (meter, at, {});
    meter.mouseDown (harness::mouseEvent (meter, at, juce::ModifierKeys::leftButtonModifier, at, 2));
    meter.mouseDoubleClick (harness::mouseEvent (meter, at, juce::ModifierKeys::leftButtonModifier, at, 2));
    meter.mouseUp (harness::mouseEvent (meter, at, {}, at, 2));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-40.0, 1.0e-4));
}

TEST_CASE ("A screen reader reads the Key Meter as Key Level")
{
    Editor host;
    host.settle();
    auto& meter = *host.meter;
    CHECK (meter.getName() == "Key Level");
    CHECK (meter.getTitle() == "Key Level");
    auto* handler = meter.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getTitle() == "Key Level");
}

TEST_CASE ("The Input History's envelope is each bin's share of 60 dB, averaged with its neighbours, nearer ones weighing more")
{
    std::array<double, 20> levels {};
    levels.fill (plugkit::levelFloorDb);
    levels[10] = 0.0;
    std::array<double, 20> shape {};
    InputHistory::envelope (levels, shape);
    // Weights 5 at the bin, 4, 3, 2, 1 outwards: 25 in all away from the ends.
    CHECK_THAT (shape[10], WithinAbs (5.0 / 25.0, 1.0e-12));
    CHECK_THAT (shape[12], WithinAbs (3.0 / 25.0, 1.0e-12));
    CHECK_THAT (shape[14], WithinAbs (1.0 / 25.0, 1.0e-12));
    CHECK (shape[15] == 0.0);
    CHECK (shape[5] == 0.0);
    // Steady sound reads as its share, to the ends.
    levels.fill (-30.0);
    InputHistory::envelope (levels, shape);
    for (const double s : shape)
        CHECK_THAT (s, WithinAbs (0.5, 1.0e-12));
}

TEST_CASE ("The Duck band is deep where the key plays, held over a short gap, ramping in and out, and none where it is silent")
{
    // Newest at the left: notes in bins 40 to 59 and 64 to 79 (a 4-bin gap between them), silence elsewhere.
    std::vector<double> key (180, plugkit::levelFloorDb);
    for (int b = 40; b < 60; ++b)
        key[static_cast<std::size_t> (b)] = -6.0;
    for (int b = 64; b < 80; ++b)
        key[static_cast<std::size_t> (b)] = -6.0;
    const auto amounts = DuckBand::amounts (key);
    REQUIRE (amounts.size() == key.size());
    CHECK (amounts[50] == 1.0);
    // Held over the gap.
    CHECK (amounts[61] == 1.0);
    CHECK (amounts[62] == 1.0);
    // Ramping out: falling, never rising, from the last note to silence.
    for (int b = 80; b < 100; ++b)
        CHECK (amounts[static_cast<std::size_t> (b + 1)] <= amounts[static_cast<std::size_t> (b)]);
    CHECK (amounts[85] > 0.0);
    CHECK (amounts[85] < 1.0);
    CHECK (amounts[120] == 0.0);
    CHECK (amounts[10] == 0.0);
    // A key under a quarter of the scale (-45 dBFS) ducks nothing.
    std::vector<double> quiet (180, -50.0);
    for (const double a : DuckBand::amounts (quiet))
        CHECK (a == 0.0);
}

TEST_CASE ("The Duck band is painted in red along the plot's top and bottom, deeper with Duck and where the key plays")
{
    std::vector<double> key (180, plugkit::levelFloorDb);
    for (int b = 0; b < 60; ++b)
        key[static_cast<std::size_t> (b)] = -3.0;
    const auto amounts = DuckBand::amounts (key);
    const juce::Rectangle<float> plot { 10.0f, 10.0f, 360.0f, 200.0f };
    const auto paint = [&] (double duck) {
        return harness::paintImage (380, 220, [&] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            DuckBand::paint (g, plot, amounts, duck);
        });
    };
    // How far down from the top the band reaches at x.
    const auto depth = [&] (const juce::Image& image, int x) {
        int y = static_cast<int> (plot.getY());
        while (y < image.getHeight() && ! near (image.getPixelAt (x, y), colour::bg0, 4))
            ++y;
        return y - static_cast<int> (plot.getY());
    };
    const auto none = paint (0.0);
    CHECK (redPixels (none, { 0, 0, 380, 220 }) == 0);

    const auto full = paint (1.0), half = paint (0.5);
    const int played = static_cast<int> (plot.getX()) + 40, silent = static_cast<int> (plot.getX()) + 300;
    // At full Duck, where the key plays: 2 px plus 0.12 of the half height (12 px).
    CHECK (depth (full, played) >= 12);
    CHECK (depth (full, played) <= 15);
    CHECK (depth (half, played) < depth (full, played));
    CHECK (depth (half, played) > depth (full, silent));
    // Where the key is silent, a 2 px edge.
    CHECK (depth (full, silent) <= 3);
    // The same along the bottom.
    CHECK_FALSE (near (full.getPixelAt (played, static_cast<int> (plot.getBottom()) - 8), colour::bg0, 4));
    CHECK (near (full.getPixelAt (silent, static_cast<int> (plot.getBottom()) - 8), colour::bg0, 4));
}

// The band's amounts at their exact values: bins held 5 either side of played bins, ramping over 9 either side, and the
// windows shortened at the span's ends.
TEST_CASE ("The Duck band's amounts exactly: held 5 bins either side of a played bin, ramping over 9, whole at the span's ends")
{
    // 41 bins silent except bins 18 to 22 at 0 dBFS: played at 17 to 23, held over 12 to 28, ramping either side.
    std::vector<double> key (41, -60.0);
    for (int b = 18; b <= 22; ++b)
        key[static_cast<std::size_t> (b)] = 0.0;
    const auto amounts = DuckBand::amounts (key);
    REQUIRE (amounts.size() == key.size());
    for (int b = 0; b < 41; ++b)
    {
        double expected;
        if (b <= 7)
            expected = 0.0;
        else if (b <= 16)
            expected = (b - 7) / 9.0;
        else if (b <= 24)
            expected = 1.0;
        else if (b <= 32)
            expected = (33 - b) / 9.0;
        else
            expected = 0.0;
        CHECK_THAT (amounts[static_cast<std::size_t> (b)], WithinAbs (expected, 1.0e-12));
    }

    // One loud bin alone is not played: its envelope peaks at 0.2, so every amount is 0.
    std::vector<double> lone (41, -60.0);
    lone[20] = 0.0;
    const auto loneAmounts = DuckBand::amounts (lone);
    REQUIRE (loneAmounts.size() == lone.size());
    for (const double a : loneAmounts)
        CHECK_THAT (a, WithinAbs (0.0, 1.0e-12));

    // 20 bins, bins 0 to 4 at 0 dBFS: bins 0 to 3 average fewer than 9 held bins, so the ramp is whole at the left end.
    std::vector<double> early (20, -60.0);
    for (int b = 0; b <= 4; ++b)
        early[static_cast<std::size_t> (b)] = 0.0;
    const auto earlyAmounts = DuckBand::amounts (early);
    REQUIRE (earlyAmounts.size() == early.size());
    for (int b = 0; b < 20; ++b)
    {
        double expected;
        if (b <= 6)
            expected = 1.0;
        else if (b <= 15)
            expected = (15 - b) / 9.0;
        else
            expected = 0.0;
        CHECK_THAT (earlyAmounts[static_cast<std::size_t> (b)], WithinAbs (expected, 1.0e-12));
    }
}

// The envelope at its edges: clamped above 0 dBFS, shortened at the span's ends, at reach 0, and into a wrong-sized shape.
TEST_CASE ("The Input History's envelope at the span's ends, above 0 dBFS, at any reach, and into a shape of the wrong size")
{
    // 20 bins at -90, bin 0 at +6 dBFS: +6 clamps to 0 dBFS. Shape[0] is 5/15, shape[1] 4/19, shape[2] 3/22.
    std::vector<double> levels (20, -90.0);
    levels[0] = 6.0;
    std::vector<double> shape (20, 0.0);
    InputHistory::envelope (levels, shape);
    CHECK_THAT (shape[0], WithinAbs (5.0 / 15.0, 1.0e-12));
    CHECK_THAT (shape[1], WithinAbs (4.0 / 19.0, 1.0e-12));
    CHECK_THAT (shape[2], WithinAbs (3.0 / 22.0, 1.0e-12));

    // reach 0 reads only the bin itself: -30 is its share, -90 clamps to 0, +6 clamps to 1, -60 reads 0.
    std::vector<double> four ({ -30.0, -90.0, 6.0, -60.0 });
    std::vector<double> atReach0 (4, 0.0);
    InputHistory::envelope (four, atReach0, 0);
    CHECK_THAT (atReach0[0], WithinAbs (0.5, 1.0e-12));
    CHECK_THAT (atReach0[1], WithinAbs (0.0, 1.0e-12));
    CHECK_THAT (atReach0[2], WithinAbs (1.0, 1.0e-12));
    CHECK_THAT (atReach0[3], WithinAbs (0.0, 1.0e-12));

    // A shape the wrong size is left as it is, filled with 7.0 either way.
    std::vector<double> twenty (20, -30.0);
    std::vector<double> tooLong (21, 7.0), tooShort (19, 7.0);
    InputHistory::envelope (twenty, tooLong);
    InputHistory::envelope (twenty, tooShort);
    for (const double s : tooLong)
        CHECK (s == 7.0);
    for (const double s : tooShort)
        CHECK (s == 7.0);
}
