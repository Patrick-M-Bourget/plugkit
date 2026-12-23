// The display pieces lifted from eq1 (eq1 at 9f171ae): the suite's palette, the point and range handles (eq1's
// tests/plugin/DisplayHandlesTest.cpp), the range bar and range ring (eq1's Detection Range bar and Dynamic Range ring,
// tests/plugin/BandPanelTest.cpp), the Display Range chip (tests/plugin/EqDisplayTest.cpp) and the Display Range fit
// (tests/plugin/DisplayRangeTest.cpp), against plain sliders and the test processor's editor rather than eq1's Bands;
// listed in eq1#231.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/display/DisplayRange.h"
#include "plugkit/ui/staple/LookAndFeel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/DisplayRangeChip.h"
#include "plugkit/ui/staple/controls/HandlePainting.h"
#include "plugkit/ui/staple/controls/Knob.h"
#include "plugkit/ui/staple/controls/RangeBar.h"
#include "plugkit/ui/staple/controls/RangeRing.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <optional>
#include <set>
#include <vector>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using plugkit::test::TestProcessor;

namespace
{
namespace tokens = staple::tokens;

juce::Point<float> centreOf (juce::Component& c) { return c.getLocalBounds().toFloat().getCentre(); }

// A press at from, a drag by by in two moves (one where the target moves under the pointer, as a range bar's handles and
// segment do, since the events are in its coordinates as it was), and a release.
void dragOn (juce::Component& target, juce::Point<float> from, juce::Point<float> by, juce::ModifierKeys mods = {}, bool moves = false)
{
    const auto left = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
    target.mouseDown (harness::mouseEvent (target, from, left, from));
    if (! moves)
        target.mouseDrag (harness::mouseEvent (target, from + by / 2.0f, left, from));
    target.mouseDrag (harness::mouseEvent (target, from + by, left, from));
    target.mouseUp (harness::mouseEvent (target, from + by, mods, from));
}

void doubleClickOn (juce::Component& target, juce::Point<float> at)
{
    const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
    target.mouseDown (harness::mouseEvent (target, at, left, at));
    target.mouseUp (harness::mouseEvent (target, at, {}, at));
    target.mouseDown (harness::mouseEvent (target, at, left, at, 2));
    target.mouseDoubleClick (harness::mouseEvent (target, at, left, at, 2));
    target.mouseUp (harness::mouseEvent (target, at, {}, at, 2));
}

// Counts a slider's gestures: each one is an undo step once its owner attaches a parameter.
struct Gestures : juce::Slider::Listener
{
    int started = 0, ended = 0;
    void sliderValueChanged (juce::Slider*) override {}
    void sliderDragStarted (juce::Slider*) override { ++started; }
    void sliderDragEnded (juce::Slider*) override { ++ended; }
};

// A range bar over a 1134 px display as eq1's editor has it: its handles over 20 Hz to 20 kHz at 120 Hz and 4.5 kHz.
struct Bar : harness::OpenEditor<TestProcessor>
{
    staple::RangeBar bar { "Detection Low", "Detection High", "Detection Range" };
    Gestures lowGestures, highGestures;

    Bar()
    {
        editor->setSize (1134, 700);
        editor->addAndMakeVisible (bar);
        bar.setBounds (staple::RangeBar::boundsAbove ({ 0, 0, 1134, 612 }, 400));
        for (auto* handle : { &bar.lowHandle(), &bar.highHandle() })
            handle->setRange (20.0, 20000.0);
        // As an attachment sets them.
        bar.lowHandle().setValue (120.0, juce::sendNotificationSync);
        bar.highHandle().setValue (4500.0, juce::sendNotificationSync);
        bar.lowHandle().addListener (&lowGestures);
        bar.highHandle().addListener (&highGestures);
        bar.setRangeColour (tokens::band[0]);
        bar.setRangeTitle ("Band 1 Detection Range");
    }
    ~Bar() { editor->removeChildComponent (&bar); }

    double low() { return bar.lowHandle().getValue(); }
    double high() { return bar.highHandle().getValue(); }
    // From the centre of handle to where frequency is on the bar.
    juce::Point<float> to (juce::Component& handle, double frequency)
    {
        return { bar.xOf (frequency) - static_cast<float> (handle.getX()) - centreOf (handle).x, 0.0f };
    }
};
} // namespace

TEST_CASE ("The suite's palette is 24 distinct colours, each with a bypassed colour of its own")
{
    std::set<juce::uint32> colours, bypassed;
    for (size_t i = 0; i < 24; ++i)
    {
        colours.insert (tokens::band[i].getARGB());
        bypassed.insert (tokens::bandBypassed[i].getARGB());
        CHECK (tokens::band[i] != tokens::bandBypassed[i]);
    }
    CHECK (colours.size() == 24);
    CHECK (bypassed.size() == 24);
}

TEST_CASE ("Point handles: 16 px in their colour with a dark 1 px ring; selected 22 px with a 2 px white ring and a 40 % glow; x1.15 on hover and while dragged")
{
    using staple::handles::pointStyle;
    const auto colour = tokens::band[3], bypassedColour = tokens::bandBypassed[3];
    const auto normal = pointStyle ({}, colour, bypassedColour);
    CHECK (normal.diameter == 16.0f);
    CHECK (normal.fill == colour);
    CHECK (normal.ring == tokens::colour::handleRing);
    CHECK (normal.ringWidth == 1.0f);
    CHECK (normal.glowAlpha == 0.0f);

    const auto selected = pointStyle ({ .selected = true }, colour, bypassedColour);
    CHECK (selected.diameter == 22.0f);
    CHECK (selected.ring == juce::Colours::white);
    CHECK (selected.ringWidth == 2.0f);
    CHECK_THAT (selected.glowAlpha, WithinAbs (0.4, 1.0e-6));

    CHECK_THAT (pointStyle ({ .hover = 1.0f }, colour, bypassedColour).diameter, WithinAbs (16.0 * 1.15, 1.0e-4));
    CHECK (pointStyle ({ .selected = true, .hover = 1.0f }, colour, bypassedColour).diameter == 22.0f);
    CHECK_THAT (pointStyle ({ .selected = true, .dragged = true }, colour, bypassedColour).diameter, WithinAbs (22.0 * 1.15, 1.0e-4));
}

TEST_CASE ("A Bypassed point handle, and every one under Global Bypass, is in its bypassed colour at 85 % with no glow; selected, its ring is 60 % white")
{
    using staple::handles::pointStyle;
    const auto colour = tokens::band[1], bypassedColour = tokens::bandBypassed[1];
    for (const auto state : { staple::handles::PointState { .selected = true, .bypassed = true },
                              staple::handles::PointState { .selected = true, .globalBypass = 1.0f } })
    {
        const auto style = pointStyle (state, colour, bypassedColour);
        CHECK (style.fill == bypassedColour.withAlpha (0.85f));
        CHECK (style.ring == juce::Colours::white.withAlpha (0.6f));
        CHECK (style.diameter == 22.0f);
        CHECK (style.glowAlpha == 0.0f);
    }
    CHECK (pointStyle ({ .bypassed = true }, colour, bypassedColour).ring == tokens::colour::handleRing);
}

TEST_CASE ("A range handle takes presses in an 18 x 26 px area around its centre, and draws in its colour at its opacity")
{
    const juce::Point<float> centre { 40.0f, 30.0f };
    const auto area = staple::handles::rangeHandleArea (centre);
    CHECK (area.getWidth() == 18.0f);
    CHECK (area.getHeight() == 26.0f);
    CHECK (area.getCentre() == centre);

    const auto drawn = [&] (float alpha) {
        return harness::paintImage (80, 60, [&] (juce::Graphics& g) { staple::handles::paintRangeHandle (g, centre, juce::Colours::red, alpha); });
    };
    // The ▲ above the centre and the ▼ below it, nothing at the centre itself (the gap between them).
    const auto full = drawn (1.0f);
    CHECK (full.getPixelAt (40, 25).getRed() > 200);
    CHECK (full.getPixelAt (40, 35).getRed() > 200);
    CHECK (full.getPixelAt (40, 30).getAlpha() == 0);
    CHECK (full.getPixelAt (5, 5).getAlpha() == 0);
    CHECK (drawn (0.55f).getPixelAt (40, 25).getAlpha() < full.getPixelAt (40, 25).getAlpha());
}

TEST_CASE ("A range bar keeps low at most high / 1.25 within 20 Hz to 20 kHz, and moving both keeps their ratio")
{
    using staple::RangeBar;
    CHECK_THAT (RangeBar::clampLow (10000.0, 4500.0), WithinAbs (3600.0, 1.0e-9));
    CHECK_THAT (RangeBar::clampLow (5.0, 4500.0), WithinAbs (20.0, 1.0e-9));
    CHECK_THAT (RangeBar::clampHigh (28000.0, 120.0), WithinAbs (20000.0, 1.0e-9));
    CHECK_THAT (RangeBar::clampHigh (100.0, 120.0), WithinAbs (150.0, 1.0e-9));
    const auto [low, high] = RangeBar::moved (120.0, 4500.0, 0.1);
    CHECK_THAT (low, WithinAbs (20.0, 1.0e-9));
    CHECK_THAT (high, WithinRel (4500.0 * 20.0 / 120.0, 1.0e-9));
    // Limits of its owner's.
    const RangeBar::Limits limits { .lowest = 50.0, .highest = 5000.0, .minimumRatio = 2.0 };
    CHECK_THAT (RangeBar::clampLow (3000.0, 4000.0, limits), WithinAbs (2000.0, 1.0e-9));
    CHECK_THAT (RangeBar::clampHigh (9000.0, 100.0, limits), WithinAbs (5000.0, 1.0e-9));
}

TEST_CASE ("A range bar's line is 190 px below its top, its handles sit at their Frequencies, and the segment reads the range")
{
    Bar b;
    auto& bar = b.bar;
    CHECK (bar.getY() + juce::roundToInt (bar.lineY()) == 400);
    CHECK (bar.getWidth() == 1134);
    CHECK_THAT (bar.frequencyAt (bar.xOf (1000.0)), WithinRel (1000.0, 1.0e-6));
    CHECK_THAT (bar.lowHandle().getBounds().toFloat().getCentreX(), WithinAbs (bar.xOf (120.0), 1.0));
    CHECK_THAT (bar.highHandle().getBounds().toFloat().getCentreX(), WithinAbs (bar.xOf (4500.0), 1.0));
    auto& segment = *harness::findChild<staple::RangeBar::Segment> (bar);
    CHECK (segment.getTitle() == "Band 1 Detection Range");
    CHECK (segment.valueText() == juce::String::fromUTF8 ("120 Hz \xe2\x80\x93 4.50 kHz"));
}

TEST_CASE ("Dragging a range bar handle or its segment is one gesture each, keeping the bar's limits")
{
    Bar b;
    auto& low = b.bar.lowHandle();
    auto& high = b.bar.highHandle();

    SECTION ("the low handle, stopped at high / 1.25")
    {
        dragOn (low, centreOf (low), b.to (low, 10000.0), {}, true);
        CHECK_THAT (b.low(), WithinAbs (4500.0 / 1.25, 1.0));
        CHECK (b.lowGestures.started == 1);
        CHECK (b.lowGestures.ended == 1);
    }
    SECTION ("the high handle, stopped at 20 kHz")
    {
        dragOn (high, centreOf (high), b.to (high, 28000.0), {}, true);
        CHECK_THAT (b.high(), WithinAbs (20000.0, 1.0));
        CHECK (b.highGestures.started == 1);
    }
    SECTION ("the segment moves both by one ratio, stopping at 20 Hz")
    {
        auto& segment = *harness::findChild<staple::RangeBar::Segment> (b.bar);
        const auto from = centreOf (segment);
        const double startFrequency = b.bar.frequencyAt (static_cast<float> (segment.getX()) + from.x);
        dragOn (segment, from, { b.bar.xOf (startFrequency * 2.0) - b.bar.xOf (startFrequency), 0.0f }, {}, true);
        CHECK_THAT (b.low(), WithinRel (240.0, 0.01));
        CHECK_THAT (b.high(), WithinRel (9000.0, 0.01));
        CHECK (b.lowGestures.started == 1);
        CHECK (b.highGestures.started == 1);
        CHECK (b.lowGestures.ended == 1);
        CHECK (b.highGestures.ended == 1);
        dragOn (segment, centreOf (segment), { -600.0f, 0.0f }, {}, true);
        CHECK_THAT (b.low(), WithinRel (20.0, 0.001));
    }
}

TEST_CASE ("Left and right on a range bar handle nudge it 1/6 octave within the bar's limits; up and down do nothing")
{
    Bar b;
    auto& high = b.bar.highHandle();
    high.grabKeyboardFocus();
    REQUIRE (high.hasKeyboardFocus (false));
    CHECK (high.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));
    CHECK_THAT (b.high(), WithinRel (4500.0 * std::pow (2.0, 1.0 / 6.0), 0.001));
    CHECK (high.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)));
    CHECK_THAT (b.high(), WithinRel (4500.0, 0.001));
    for (int press = 0; press < 40; ++press)
        high.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
    CHECK_THAT (b.high(), WithinRel (120.0 * 1.25, 0.001));
    CHECK_FALSE (high.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK_FALSE (high.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
}

TEST_CASE ("Range bar edges: a move stopped at 20 kHz keeps the ratio, a range wider than the limits, another axis, and the low handle's nudges")
{
    using staple::RangeBar;

    // A move stopped at the top: the high limit is kept at 20 kHz and the low one keeps the ratio.
    const auto top = RangeBar::moved (120.0, 4500.0, 10.0);
    CHECK_THAT (top.first, WithinAbs (20000.0 * 120.0 / 4500.0, 1.0e-9));
    CHECK_THAT (top.second, WithinAbs (20000.0, 1.0e-9));

    // A range wider than the limits: both limits are held at the floor and the ceiling.
    const auto wide = RangeBar::moved (10.0, 40000.0, 1.0);
    CHECK_THAT (wide.first, WithinAbs (20.0, 1.0e-9));
    CHECK_THAT (wide.second, WithinAbs (20000.0, 1.0e-9));

    // A move stopped at its owner's floor: the low limit is kept at 50 Hz and the high one keeps the ratio.
    const RangeBar::Limits limits { .lowest = 50.0, .highest = 5000.0, .minimumRatio = 2.0 };
    const auto stopped = RangeBar::moved (100.0, 1000.0, 0.25, limits);
    CHECK_THAT (stopped.first, WithinAbs (50.0, 1.0e-9));
    CHECK_THAT (stopped.second, WithinAbs (500.0, 1.0e-9));

    // The clamps with no room left between the limits: the other limit is at the floor and at the ceiling.
    CHECK_THAT (RangeBar::clampLow (100.0, 20.0), WithinAbs (20.0, 1.0e-9));
    CHECK_THAT (RangeBar::clampHigh (100.0, 19000.0), WithinAbs (20000.0, 1.0e-9));

    // Another axis: the bar re-places its handles on it.
    Bar b;
    b.bar.setAxis (100.0, 10000.0);
    CHECK_THAT (b.bar.xOf (100.0), WithinAbs (0.0, 0.01));
    CHECK_THAT (b.bar.xOf (10000.0), WithinAbs (1134.0, 0.01));
    CHECK_THAT (b.bar.xOf (1000.0), WithinAbs (567.0, 0.01));
    CHECK_THAT (b.bar.frequencyAt (567.0f), WithinRel (1000.0, 1.0e-4));
    CHECK_THAT (b.bar.lowHandle().getBounds().toFloat().getCentreX(), WithinAbs (b.bar.xOf (120.0), 1.0));

    // The low handle nudges 1/6 octave a press within the bar's limits, whatever the axis.
    auto& low = b.bar.lowHandle();
    low.grabKeyboardFocus();
    REQUIRE (low.hasKeyboardFocus (false));
    for (int press = 0; press < 60; ++press)
        low.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
    CHECK_THAT (b.low(), WithinAbs (3600.0, 1.0e-6));
    for (int press = 0; press < 60; ++press)
        low.keyPressed (juce::KeyPress (juce::KeyPress::leftKey));
    CHECK_THAT (b.low(), WithinAbs (20.0, 1.0e-6));
}

namespace
{
// A Gain knob with a range ring around it, as eq1's Band panel has its Gain knob and Dynamic Range ring, in the test
// processor's editor so the ring follows the editor's tick.
struct Ring : harness::OpenEditor<TestProcessor>
{
    staple::Knob gain { tokens::knob::gain, "Gain" };
    std::unique_ptr<staple::RangeRing> ring;
    std::optional<double> live;
    bool isBypassed = false;

    Ring()
    {
        editor->addAndMakeVisible (gain);
        gain.setBounds (20, 20, gain.getIdealSize(), gain.getIdealSize());
        gain.setRange (-30.0, 30.0);
        ring = std::make_unique<staple::RangeRing> (gain, "Dynamic Range");
        editor->addAndMakeVisible (*ring);
        ring->setBounds (gain.getBounds());
        ring->setRange (-30.0, 30.0, 0.5);
        ring->liveValue = [this] { return live; };
        ring->bypassed = [this] { return isBypassed; };
        ring->setActive (true);
    }
    ~Ring()
    {
        ring.reset();
        editor->removeChildComponent (&gain);
    }

    // On the ring's lane above the knob's face (the Gain knob's lane at r + 10).
    juce::Point<float> onRing() { return gain.getFaceCentre().translated (0.0f, -(33.0f + 10.0f)); }
};
} // namespace

TEST_CASE ("Outer ring hover and Option drag light only the range until release")
{
    Ring r;
    auto& k = r.gain;
    k.setLook (staple::Knob::Look::refined);
    const auto face = k.getFaceCentre(), lane = r.onRing();
    const auto centre = harness::mouseEvent (k, face, {}, face);
    const auto edge = harness::mouseEvent (k, lane, {}, lane);
    k.mouseEnter (centre);
    CHECK (k.isLit());
    CHECK_FALSE (k.isRingLit());
    k.mouseMove (edge);
    CHECK_FALSE (k.isLit());
    CHECK (k.isRingLit());
    k.mouseMove (centre);
    CHECK (k.isLit());
    CHECK_FALSE (k.isRingLit());
    k.mouseDown (harness::mouseEvent (k, face, juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier, face));
    CHECK_FALSE (k.isLit());
    CHECK (k.isRingLit());
    k.mouseUp (centre);
    CHECK_FALSE (k.isRingLit());
    CHECK (k.isLit());
    k.mouseEnter (edge);
    k.mouseDown (harness::mouseEvent (k, lane, juce::ModifierKeys::leftButtonModifier, lane));
    k.mouseExit (edge);
    CHECK (k.isRingLit());
    k.mouseUp (centre);
    CHECK_FALSE (k.isRingLit());
    CHECK_FALSE (k.isLit());
}

TEST_CASE ("Dragging a knob's range ring sets the range, 60 per 200 px, and a double-click on it sets 0; the knob is untouched")
{
    Ring r;
    REQUIRE (r.gain.isOnRing (r.onRing()));
    Gestures gestures;
    r.ring->addListener (&gestures);
    dragOn (r.gain, r.onRing(), { 0.0f, -50.0f }); // up 50 px: +15
    CHECK_THAT (r.ring->getValue(), WithinAbs (15.0, 1.0e-4));
    CHECK_THAT (r.gain.getValue(), WithinAbs (0.0, 1.0e-4));
    CHECK (gestures.started == 1);
    CHECK (gestures.ended == 1);
    doubleClickOn (r.gain, r.onRing());
    CHECK_THAT (r.ring->getValue(), WithinAbs (0.0, 1.0e-4));
    r.ring->removeListener (&gestures);
}

TEST_CASE ("A range ring is faint while bypassed, and its live arc follows the live value while it has a range")
{
    Ring r;
    CHECK (r.ring->setsRange());
    CHECK_THAT (r.ring->rangeAlpha(), WithinAbs (0.85, 1.0e-6));
    r.isBypassed = true;
    CHECK_THAT (r.ring->rangeAlpha(), WithinAbs (0.3, 1.0e-6));
    r.isBypassed = false;

    r.ring->setValue (-12.0);
    r.live = -4.0;
    harness::settle (120);
    REQUIRE (r.ring->liveGainShown().has_value());
    CHECK_THAT (*r.ring->liveGainShown(), WithinAbs (-4.0, 1.0e-9));

    // Not heard: no arc.
    r.live.reset();
    harness::settle (120);
    CHECK_FALSE (r.ring->liveGainShown().has_value());

    // No range: no arc, whatever the live value.
    r.live = -4.0;
    r.ring->setValue (0.0);
    harness::settle (120);
    CHECK_FALSE (r.ring->liveGainShown().has_value());
}

TEST_CASE ("A range ring is absent from its knob and from Tab while unavailable")
{
    Ring r;
    r.ring->setAvailable (false);
    CHECK_FALSE (r.ring->isVisible());
    CHECK_FALSE (r.gain.isOnRing (r.onRing()));
    const auto face = r.gain.getValue();
    const auto span = r.ring->getValue();
    r.gain.mouseWheelMove (harness::mouseEvent (r.gain, r.onRing()), harness::wheelTurn());
    r.ring->ringCommitTypedText ("-7.5");
    CHECK (r.gain.getValue() == face);
    CHECK (r.ring->getValue() == span);
    r.ring->setAvailable (true);
    CHECK (r.ring->isVisible());
    CHECK (r.gain.isOnRing (r.onRing()));
    CHECK (r.ring->getAccessibilityHandler()->getRole() == juce::AccessibilityRole::slider);
}

TEST_CASE ("The Display Range chip reads the range, offers 6, 12 and 30 dB with the current one ticked, and follows a range set elsewhere")
{
    harness::OpenEditor<TestProcessor> host;
    int range = 12;
    staple::DisplayRangeChip chip ([&] { return range; }, [&] (int db) { range = db; });
    host.editor->addAndMakeVisible (chip);
    chip.setBounds (juce::Rectangle<int> (0, 0, chip.getIdealWidth(), 26).withRightX (500));
    CHECK (chip.getButtonText() == juce::String::fromUTF8 ("\xc2\xb1" "12 dB"));
    CHECK (chip.getTitle() == "Display Range");

    const auto menu = chip.menu();
    juce::StringArray items, ticked;
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
    {
        items.add (it.getItem().text);
        if (it.getItem().isTicked)
            ticked.add (it.getItem().text);
    }
    CHECK (items == juce::StringArray { juce::String::fromUTF8 ("\xc2\xb1" "6 dB"), juce::String::fromUTF8 ("\xc2\xb1" "12 dB"),
                                        juce::String::fromUTF8 ("\xc2\xb1" "30 dB") });
    CHECK (ticked == juce::StringArray { juce::String::fromUTF8 ("\xc2\xb1" "12 dB") });

    harness::actionOf (menu, juce::String::fromUTF8 ("\xc2\xb1" "30 dB")) ();
    CHECK (range == 30);
    CHECK (chip.getButtonText() == juce::String::fromUTF8 ("\xc2\xb1" "30 dB"));
    CHECK (chip.getRight() == 500);

    range = 6; // zoomed by its owner
    harness::settle (200);
    CHECK (chip.getButtonText() == juce::String::fromUTF8 ("\xc2\xb1" "6 dB"));
    CHECK (chip.getRight() == 500);
    host.editor->removeChildComponent (&chip);
}

TEST_CASE ("The Display Range zooms out only when a gain changes beyond it, to the smallest range that fits every gain, never back in")
{
    using plugkit::ui::display::fittedDisplayRangeDb;
    using Gains = std::vector<std::optional<double>>;
    const Gains seen { 0.0, std::nullopt, 4.0 };
    // Within: unchanged.
    CHECK (fittedDisplayRangeDb (12, seen, Gains { 10.0, std::nullopt, 4.0 }) == 12);
    // Exactly at the edge doesn't zoom.
    CHECK (fittedDisplayRangeDb (12, seen, Gains { 12.0, std::nullopt, 4.0 }) == 12);
    // Beyond: the smallest that fits.
    CHECK (fittedDisplayRangeDb (6, seen, Gains { -10.0, std::nullopt, 4.0 }) == 12);
    CHECK (fittedDisplayRangeDb (12, seen, Gains { 15.0, std::nullopt, 4.0 }) == 30);
    CHECK (fittedDisplayRangeDb (12, seen, Gains { 45.0, std::nullopt, 4.0 }) == 30);
    // A gain coming in beyond it zooms; one unchanged beyond it doesn't, but is fitted when another zooms.
    CHECK (fittedDisplayRangeDb (6, seen, Gains { 0.0, 8.0, 4.0 }) == 12);
    CHECK (fittedDisplayRangeDb (6, Gains { 0.0, std::nullopt, 20.0 }, Gains { 0.0, std::nullopt, 20.0 }) == 6);
    CHECK (fittedDisplayRangeDb (6, Gains { 0.0, std::nullopt, 20.0 }, Gains { 8.0, std::nullopt, 20.0 }) == 30);
    // Coming back within a smaller range leaves it.
    CHECK (fittedDisplayRangeDb (30, Gains { 20.0 }, Gains { 2.0 }) == 30);
}

TEST_CASE ("Range ring edges: Shift drags 60 dB per 800 px, the ring rounds to 0.5 itself, and typed text is one gesture")
{
    Ring r;
    Gestures gestures;
    r.ring->addListener (&gestures);
    r.ring->setRange (-30.0, 30.0, 0.0);
    // Shift: 44 px is 3.3 dB, rounded to 0.5.
    dragOn (r.gain, r.onRing(), { 0.0f, -44.0f }, juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
    CHECK_THAT (r.ring->getValue(), WithinAbs (3.5, 1.0e-9));
    CHECK_THAT (r.gain.getValue(), WithinAbs (0.0, 1.0e-4));
    // No Shift: 7 px is 2.1 dB, so 3.5 rounds to 5.5.
    dragOn (r.gain, r.onRing(), { 0.0f, -7.0f });
    CHECK_THAT (r.ring->getValue(), WithinAbs (5.5, 1.0e-9));

    r.ring->spokenValue = [] (double v) { return juce::String (v, 1) + " dB"; };
    r.ring->setValue (-12.0);
    CHECK (r.ring->ringTextToType() == "-12.0");
    CHECK (r.ring->ringValue() == "-12.0 dB");

    gestures.started = 0;
    gestures.ended = 0;
    r.ring->ringCommitTypedText ("-7.5");
    CHECK_THAT (r.ring->getValue(), WithinAbs (-7.5, 1.0e-9));
    CHECK (gestures.started == 1);
    CHECK (gestures.ended == 1);
    r.ring->ringCommitTypedText ("45");
    CHECK_THAT (r.ring->getValue(), WithinAbs (30.0, 1.0e-9));

    r.ring->removeListener (&gestures);
}

TEST_CASE ("Range ring edges: a ring not setting a range is never faint, and ignores drags and typed text")
{
    Ring r;
    Gestures gestures;
    r.ring->addListener (&gestures);
    r.ring->setValue (-6.0);
    r.ring->setActive (false);
    r.isBypassed = true;
    CHECK_THAT (r.ring->rangeAlpha(), WithinAbs (0.85, 1.0e-6));

    dragOn (r.gain, r.onRing(), { 0.0f, -50.0f });
    CHECK_THAT (r.ring->getValue(), WithinAbs (-6.0, 1.0e-9));
    CHECK_THAT (r.gain.getValue(), WithinAbs (0.0, 1.0e-9));
    CHECK (gestures.started == 0);

    r.ring->ringCommitTypedText ("5");
    CHECK_THAT (r.ring->getValue(), WithinAbs (-6.0, 1.0e-9));

    r.ring->removeListener (&gestures);
}
