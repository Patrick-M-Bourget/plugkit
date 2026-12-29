// New in plugkit, with the Time-effect View, the Field floor and the Input History lifted from delay1 (delay1 at 923bc0d):
// a view of each kind against plugkit's test editor (TestProcessor.h), its Threshold standing in for a handle dragged up
// and down (a Decay) and its Gain for one dragged sideways (a Time). delay1's own cases (its echoes, its Time, Feedback
// and Width) stay in delay1.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/DelayControls.h"
#include "plugkit/ui/FieldFloor.h"
#include "plugkit/ui/InputHistory.h"
#include "plugkit/ui/TimeEffectView.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/LookAndFeel.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using plugkit::ui::FieldFloor;
using plugkit::ui::InputHistory;
using plugkit::ui::TimeEffectView;
using Axis = TimeEffectView::Handle::Axis;

namespace
{
namespace colour = staple::tokens::colour;

// A time effect's view for the tests: a Decay handle on Threshold, dragged up half a dB a pixel, and a Time handle on
// Gain, dragged right a tenth of a dB a pixel; on the view picked last ("Field"), a reverb's floor with its early
// reflections as pixel clusters and its tail as a haze, and otherwise a tail's curve.
class TestView final : public TimeEffectView
{
public:
    using TimeEffectView::LabelSpace;
    using TimeEffectView::Placement;
    using TimeEffectView::readoutHandle;

    TestView (const juce::StringArray& names, juce::RangedAudioParameter& threshold, juce::RangedAudioParameter& gain)
        : TimeEffectView ("Test View", names),
          fieldIndex (names.size() - 1),
          decay (addHandle (threshold, "Decay", Axis::vertical, [] (double from, float pixels, bool fine) { return from + pixels * (fine ? 0.25 : 1.0) * 0.5; })),
          time (addHandle (gain, "Time", Axis::horizontal, [] (double from, float pixels, bool fine) { return from + pixels * (fine ? 0.25 : 1.0) * 0.1; }))
    {
        setStateWords ("Ringing", "Frozen");
        setFrozenCaption (juce::String::fromUTF8 ("FROZEN \xc2\xb7 HOLDING THE TAIL"));
        onViewPicked = [this] (int index) { setView (index); };
        floor.setTimeScale (0.05, 0.35);
        // The pointer far away, whatever the machine's mouse does: a test moves it where it needs it.
        pointerOnScreen = [] { return juce::Point<int> (-10000, -10000); };
    }

    void resized() override
    {
        TimeEffectView::resized();
        floor.setArea (getLocalBounds().toFloat());
        decay.place ({ getWidth() * 0.5f, 120.0f });
        time.place ({ getWidth() * 0.25f, 200.0f });
    }

    void paintView (juce::Graphics& g) override
    {
        if (view() == fieldIndex)
            paintField (g);
        else
        {
            juce::Path tail;
            tail.startNewSubPath (40.0f, 60.0f);
            tail.quadraticTo (getWidth() * 0.3f, getHeight() - 40.0f, getWidth() - 20.0f, getHeight() - 30.0f);
            g.setColour (accent().withAlpha (0.7f));
            g.strokePath (tail, juce::PathStrokeType (1.5f));
        }
    }

    // The handles and their pills, crisp over the faded edges.
    void paintOverFades (juce::Graphics& g) override
    {
        paintHandle (g, decay);
        paintPill (g, decay.centre(), "Decay " + juce::String (decay.getValue(), 1), decay.isLit());
        paintRing (g, time.centre(), time.isLit(), true);
        paintPill (g, time.centre(), "Time", time.isLit());
    }

    void paintField (juce::Graphics& g)
    {
        floor.paintGrid (g);
        std::vector<FieldFloor::Mark> marks;
        for (const double t : { 0.05, 0.1, 0.25, 0.5, 1.0 })
            marks.push_back ({ floor.depthOf (t), FieldFloor::timeText (t) });
        floor.paintDepthMarks (g, marks);
        // The tail's haze: grains strewn over the floor, fewer farther back.
        juce::Random random (172);
        for (int i = 0; i < 700; ++i)
        {
            const double t = 0.02 + 0.6 * std::pow (random.nextDouble(), 1.6);
            const double pan = (random.nextDouble() * 2.0 - 1.0) * 1.3;
            const auto at = floor.point (floor.depthOf (t), pan);
            const auto cell = static_cast<float> (2.0 + 3.0 * FieldFloor::scaleOf (floor.depthOf (t)));
            g.setColour (accent().withAlpha (static_cast<float> (0.25 + 0.5 * random.nextDouble())));
            g.fillRect (juce::Rectangle<float> (cell, cell).withCentre (at));
        }
        floor.paintInput (g, -12.0, hintAlpha());
        // The early reflections: clusters of cells, each at its time and pan, smaller as they recede.
        for (const auto& [t, pan] : std::array { std::pair { 0.012, -0.7 }, std::pair { 0.019, 0.5 }, std::pair { 0.027, -0.3 },
                                                std::pair { 0.034, 0.9 }, std::pair { 0.045, -1.0 } })
        {
            const auto centre = floor.point (floor.depthOf (t), pan);
            const auto s = static_cast<float> (FieldFloor::scaleOf (floor.depthOf (t)));
            const float cell = std::max (3.0f, 7.0f * s);
            for (int y = -2; y <= 2; ++y)
                for (int x = -2; x <= 2; ++x)
                    if (x * x + y * y <= 5)
                    {
                        g.setColour (accent().withAlpha (0.85f));
                        g.fillRect (juce::Rectangle<float> (cell, cell).withCentre (centre.translated (x * (cell + 1.0f), y * (cell + 1.0f))));
                    }
        }
        floor.paintWidth (g, false, false, accent(), hintAlpha());
    }

    // The view's open-area changes, counted by the test.
    int openAreaChanges = 0;
    void openAreaChanged() override { ++openAreaChanges; }

    const int fieldIndex;
    FieldFloor floor;
    Handle& decay;
    Handle& time;
};

// The test editor with views added to it.
struct Editor : harness::OpenEditor<TestProcessor>
{
    TestView& add (const juce::StringArray& views, juce::Rectangle<int> bounds = { 20, 20, 900, 420 })
    {
        owned.push_back (std::make_unique<TestView> (views, parameter (TestProcessor::thresholdId), parameter (TestProcessor::gainId)));
        auto& view = *owned.back();
        editor->addAndMakeVisible (view);
        view.setBounds (bounds);
        return view;
    }

    ~Editor()
    {
        for (auto& c : owned)
            editor->removeChildComponent (c.get());
        owned.clear();
    }

    int undoSteps() { return processor.editHistory().undoSteps(); }

    std::vector<std::unique_ptr<TestView>> owned;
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

// The view as drawn on the window's ground, its switch, handles and state light included, at 1x.
juce::Image render (TimeEffectView& view)
{
    return harness::paintImage (view.getWidth(), view.getHeight(), [&view] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        view.paintEntireComponent (g, true);
    });
}

// Whether a pixel is near colour.
bool near (juce::Colour pixel, juce::Colour colour, int tolerance = 24)
{
    return std::abs (pixel.getRed() - colour.getRed()) <= tolerance && std::abs (pixel.getGreen() - colour.getGreen()) <= tolerance
           && std::abs (pixel.getBlue() - colour.getBlue()) <= tolerance;
}

// How many pixels of area are brighter than a dark well: drawn text or lines.
int litPixels (const juce::Image& image, juce::Rectangle<int> area)
{
    int lit = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (const auto p = image.getPixelAt (x, y); p.getAlpha() > 100 && p.getBrightness() > 0.35f)
                ++lit;
    return lit;
}

} // namespace

TEST_CASE ("Time-effect readouts avoid neighbours, stay on the chosen side and follow the active Width arrow")
{
    using Box = juce::Rectangle<float>;
    using Side = TestView::Placement;
    const Box safe (4, 46, 392, 154);
    const std::array obstacles { Box (187, 107, 26, 26), Box (210, 80, 20, 22) };
    const TestView::LabelSpace busy { safe, obstacles }, clear { safe, {} };
    std::optional<std::size_t> side;
    const auto moved = busy.place ({ 200, 120 }, 120, 24, Side::above, 0, true, &side);
    REQUIRE (busy.fits (moved));
    CHECK (moved.getY() > 120);
    CHECK (clear.place ({ 200, 120 }, 120, 24, Side::above, 0, true, &side) == moved);
    CHECK (clear.place ({ 200, 120 }, 120, 24, Side::above).getBottom() < 120);
    const auto left = busy.place ({ 35, 180 }, 110, 24, Side::leftArrow);
    const auto right = busy.place ({ 365, 180 }, 110, 24, Side::rightArrow);
    CHECK (busy.fits (left));
    CHECK (busy.fits (right));
    CHECK (left.getRight() < safe.getCentreX());
    CHECK (right.getX() > safe.getCentreX());
}

TEST_CASE ("A two-axis Trail drag owns the readout over a hovered partner and either handle's keyboard focus")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    auto& time = view.time;
    auto& feedback = view.decay;
    time.alsoDrags (&feedback);
    time.grabKeyboardFocus();
    if (time.hasKeyboardFocus (false)) CHECK (view.readoutHandle() == &time);
    const auto over = harness::mouseEvent (feedback, feedback.centre() - feedback.getPosition().toFloat(), {});
    feedback.mouseEnter (over);
    CHECK (view.readoutHandle() == &feedback);
    const auto at = time.centre() - time.getPosition().toFloat();
    time.mouseDown (harness::mouseEvent (time, at, juce::ModifierKeys::leftButtonModifier));
    CHECK (feedback.isDragged());
    CHECK (view.readoutHandle() == &time);
    time.mouseUp (harness::mouseEvent (time, at, {}));
    CHECK (view.readoutHandle() == &feedback);
    feedback.mouseExit (over);
}

TEST_CASE ("Tap Lane uses themed value ink for all fields and stays above the covered panel")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    view.setCoveredBottom (100);
    view.setColour (staple::LookAndFeel::inkId, juce::Colours::lime);
    const auto image = harness::paintImage (view.getWidth(), view.getHeight(), [&] (juce::Graphics& g) {
        view.paintPill (g, { 200, 315 }, juce::String::fromUTF8 ("Tap 2 \xc2\xb7 62% \xc2\xb7 0.0 dB \xc2\xb7 L30"), true);
    });
    int first = image.getWidth(), last = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            if (near (image.getPixelAt (x, y), juce::Colours::lime, 64))
            {
                first = std::min (first, x);
                last = std::max (last, x);
            }
    CHECK (last - first > 70); // The value includes fraction, level and pan.
    CHECK (litPixels (image, { 0, 320, view.getWidth(), 100 }) == 0);
}

TEST_CASE ("A Time-effect View has a switch of two or three views, titled with their names, and a pick calls its owner")
{
    Editor host;
    auto& two = host.add ({ "Trail", "Field" });
    auto& three = host.add ({ "Tail", "Room", "Field" }, { 20, 460, 900, 280 });
    host.settle();

    CHECK (two.viewSwitch().getTitle() == "View");
    CHECK (two.viewSwitch().segment (0).getTitle() == "Trail");
    CHECK (two.viewSwitch().segment (1).getTitle() == "Field");
    CHECK (three.viewSwitch().segment (1).getTitle() == "Room");
    CHECK (three.viewSwitch().segment (2).getTitle() == "Field");
    // In the top-left corner, as wide as its names need.
    CHECK (two.viewSwitch().getBounds() == juce::Rectangle<int> (TimeEffectView::switchLeft, TimeEffectView::switchTop, two.viewSwitch().idealWidth(),
                                                                staple::SegmentedSwitch::height));
    CHECK (three.viewSwitch().getWidth() > two.viewSwitch().getWidth());

    int picked = -1;
    three.onViewPicked = [&] (int index) {
        picked = index;
        three.setView (index);
    };
    const int steps = host.undoSteps();
    three.viewSwitch().segment (2).onClick();
    CHECK (picked == 2);
    CHECK (three.view() == 2);
    CHECK (three.viewSwitch().segment (2).getToggleState());
    // A view is the editor's, in no undo step.
    CHECK (host.undoSteps() == steps);
    three.setView (0);
    CHECK (three.viewSwitch().chosen() == 0);
}

TEST_CASE ("Time effect actions and the Duck & Gate card follow an inset display")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field", "Frequency" });
    view.setBounds (17, 23, 700, 320);
    const auto selector = view.viewSwitch().getBounds() + view.getPosition();
    const auto freeze = view.freezeTarget();
    const auto taps = view.tapsTarget();
    CHECK (freeze == TimeEffectView::freezeBounds (selector));
    CHECK (taps == view.keyListenTarget().translated (freeze.getWidth() + TimeEffectView::lightGap / 2, 0));
    CHECK (view.keyListenTarget() == freeze.translated (freeze.getWidth() + TimeEffectView::lightGap / 2, 0));
    const auto card = view.duckGateArea();
    constexpr int gap = staple::tokens::layout::gap;
    CHECK (card.getY() == taps.getBottom() + gap);
    CHECK (card.getBottom() == view.getBottom());
    CHECK (card.getX() == view.getX() + gap);
    CHECK (card.getRight() == view.getRight() - gap);
}

TEST_CASE ("A view with no state words draws no State Light, its top row clear right of the switch")
{
    Editor host;
    auto& view = host.add ({ "Tail", "Room", "Field" });
    view.setStateWords ({}, {});
    host.settle();
    CHECK_FALSE (view.hasStateLight());
    const auto dot = juce::Point<int> (view.viewSwitch().getRight() + TimeEffectView::lightGap + 3,
                                       TimeEffectView::switchTop + staple::SegmentedSwitch::height / 2);
    const juce::Rectangle<int> light { dot.x - 4, TimeEffectView::switchTop, 100, staple::SegmentedSwitch::height };
    const auto running = render (view);
    CHECK (litPixels (running, light) == 0);
    view.setFrozen (true);
    CHECK (litPixels (render (view), light) == 0);
    CHECK (TimeEffectView::afterSwitch (view.viewSwitch().getRight()) == view.viewSwitch().getRight() + TimeEffectView::lightGap);
}

TEST_CASE ("State Light words: the running word alone decides, and words cleared or set again after a render")
{
    Editor host;
    auto& view = host.add ({ "Tail", "Room", "Field" });
    const auto dot = juce::Point<int> (view.viewSwitch().getRight() + TimeEffectView::lightGap + 3,
                                       TimeEffectView::switchTop + staple::SegmentedSwitch::height / 2);
    const juce::Rectangle<int> light { dot.x - 4, TimeEffectView::switchTop, 100, staple::SegmentedSwitch::height };
    const juce::Rectangle<int> word { dot.x + 12, TimeEffectView::switchTop, 80, staple::SegmentedSwitch::height };

    // (a) Default words: cleared to nothing, then set back again after a render.
    host.settle();
    CHECK (litPixels (render (view), light) > 10);
    CHECK (litPixels (render (view), word) > 10);
    view.setStateWords ({}, {});
    CHECK_FALSE (view.hasStateLight());
    CHECK (litPixels (render (view), light) == 0);
    view.setStateWords ("Ringing", "Frozen");
    CHECK (view.hasStateLight());
    CHECK (litPixels (render (view), light) > 10);
    CHECK (litPixels (render (view), word) > 10);

    // (b) A running word left out takes the light away even while Frozen is the word shown.
    view.setStateWords ({}, "Frozen");
    CHECK_FALSE (view.hasStateLight());
    CHECK (litPixels (render (view), light) == 0);
    view.setFrozen (true);
    CHECK (view.stateText() == "Frozen");
    CHECK_FALSE (view.hasStateLight());
    CHECK (litPixels (render (view), light) == 0);
    view.setFrozen (false);

    // (c) A running word with no frozen word still lights the dot and shows its word.
    view.setStateWords ("Ringing", {});
    CHECK (view.hasStateLight());
    CHECK (near (render (view).getPixelAt (dot.x, dot.y), colour::text1));
    CHECK (litPixels (render (view), light) > 10);
    CHECK (litPixels (render (view), word) > 10);
}

TEST_CASE ("The State Light reads its running word in the Graphite accent, and the frozen one in ice blue under an icy tint and a caption while Freeze holds")
{
    Editor host;
    auto& view = host.add ({ "Tail", "Room", "Field" });
    host.settle();
    CHECK (view.stateText() == "Ringing");
    CHECK (view.accent() == colour::text1);
    const auto dot = juce::Point<int> (view.viewSwitch().getRight() + TimeEffectView::lightGap + 3,
                                       TimeEffectView::switchTop + staple::SegmentedSwitch::height / 2);
    const auto running = render (view);
    CHECK (near (running.getPixelAt (dot.x, dot.y), colour::text1));
    // The word, right of the dot.
    const juce::Rectangle<int> word { dot.x + 12, TimeEffectView::switchTop, 80, staple::SegmentedSwitch::height };
    CHECK (litPixels (running, word) > 10);
    // No caption across the top while it runs.
    const juce::Rectangle<int> caption { view.getWidth() / 2 - 60, TimeEffectView::switchTop, 120, staple::SegmentedSwitch::height };
    CHECK (litPixels (running, caption) == 0);

    view.setFrozen (true);
    CHECK (view.isFrozen());
    CHECK (view.stateText() == "Frozen");
    CHECK (view.accent() == colour::freeze);
    const auto frozen = render (view);
    CHECK (near (frozen.getPixelAt (dot.x, dot.y), colour::freeze));
    CHECK (litPixels (frozen, caption) > 10);
    // An icy glow from the open area's middle, where the view draws nothing of its own, that has thinned to nothing
    // by the edges: no tinted box.
    const auto well = view.openArea().getCentre().toInt();
    const auto blueness = [] (juce::Colour c) { return c.getBlue() - c.getRed(); };
    CHECK (blueness (frozen.getPixelAt (well.x, well.y)) > blueness (running.getPixelAt (well.x, well.y)) + 5);
    for (const auto edge : { juce::Point<int> (view.getWidth() - 3, view.getHeight() / 2), juce::Point<int> (view.getWidth() / 2, 2) })
    {
        CAPTURE (edge.x, edge.y);
        CHECK (std::abs (blueness (frozen.getPixelAt (edge.x, edge.y)) - blueness (running.getPixelAt (edge.x, edge.y))) <= 1);
    }

    view.setFrozen (false);
    CHECK (view.stateText() == "Ringing");
    CHECK (render (view).getPixelAt (well.x, well.y) == running.getPixelAt (well.x, well.y));
}

TEST_CASE ("Freeze's caption goes across the top by default, or at the bottom right where the view places it there")
{
    Editor host;
    auto& view = host.add ({ "Tail", "Room", "Field" });
    host.settle();
    CHECK (view.captionPlace() == TimeEffectView::CaptionPlace::top);
    const int row = staple::SegmentedSwitch::height;
    const juce::Rectangle<int> top { 0, TimeEffectView::switchTop, view.getWidth(), row };
    const juce::Rectangle<int> bottom { 0, view.getHeight() - TimeEffectView::switchTop - row, view.getWidth(), row };
    // Where the caption is drawn: the pixels that differ from the same frozen view with no caption.
    view.setFrozen (true);
    const auto drawnWhere = [&] (const juce::String& caption) {
        view.setFrozenCaption ({});
        const auto without = render (view);
        view.setFrozenCaption (caption);
        const auto with = render (view);
        juce::Rectangle<int> drawn;
        for (int y = 0; y < with.getHeight(); ++y)
            for (int x = 0; x < with.getWidth(); ++x)
                if (with.getPixelAt (x, y) != without.getPixelAt (x, y))
                    drawn = drawn.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : drawn.getUnion ({ x, y, 1, 1 });
        return drawn;
    };
    const auto caption = juce::String::fromUTF8 ("FROZEN \xc2\xb7 HOLDING THE TAIL");
    const auto across = drawnWhere (caption);
    REQUIRE_FALSE (across.isEmpty());
    CHECK (top.contains (across));
    CHECK (std::abs (across.getCentreX() - view.getWidth() / 2) <= 2);

    auto& repaints = harness::countRepaintsOf (view);
    view.setCaptionPlace (TimeEffectView::CaptionPlace::bottomRight);
    CHECK (repaints.count > 0);
    view.setCachedComponentImage (nullptr);
    CHECK (view.captionPlace() == TimeEffectView::CaptionPlace::bottomRight);
    CHECK (view.captionArea() == bottom.withTrimmedRight (TimeEffectView::cornerRight).toFloat());
    const auto corner = drawnWhere (caption);
    REQUIRE_FALSE (corner.isEmpty());
    CHECK (bottom.contains (corner));
    // Ending cornerRight in from the right edge, as the corner name does at the top.
    CHECK (corner.getRight() <= view.getWidth() - TimeEffectView::cornerRight + 1);
    CHECK (corner.getRight() >= view.getWidth() - TimeEffectView::cornerRight - 3);
    CHECK (std::abs (corner.getWidth() - across.getWidth()) <= 1);

    // Under a floating slab the caption keeps clear of it: the same row, up from the open area's bottom instead.
    view.setCoveredBottom (60);
    CHECK (view.openArea() == view.getLocalBounds().withTrimmedBottom (60).toFloat());
    CHECK (view.captionArea() == bottom.translated (0, -60).withTrimmedRight (TimeEffectView::cornerRight).toFloat());
    const auto clear = drawnWhere (caption);
    REQUIRE_FALSE (clear.isEmpty());
    CHECK (clear.getBottom() <= view.getHeight() - 60);
    view.setCoveredBottom (0);

    // Only while Freeze holds.
    view.setFrozen (false);
    const auto running = render (view);
    view.setFrozenCaption ({});
    CHECK (render (view).getPixelAt (corner.getCentreX(), corner.getCentreY()) == running.getPixelAt (corner.getCentreX(), corner.getCentreY()));
}

TEST_CASE ("A Time-effect View names its sound at the top right only when given a name, and shows a message in a card at its centre")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    const juce::Rectangle<int> corner { view.getWidth() - 120, TimeEffectView::switchTop, 120 - TimeEffectView::cornerRight + 2,
                                        staple::SegmentedSwitch::height };
    CHECK (litPixels (render (view), corner) == 0);
    view.setCornerName ("Room");
    CHECK (view.cornerName() == "Room");
    CHECK (litPixels (render (view), corner) > 10);

    const auto centre = view.getLocalBounds().getCentre();
    CHECK (view.message().isEmpty());
    view.setMessage (TimeEffectView::missingSidechainText);
    CHECK (view.message() == "No sidechain connected. Send one from your DAW, or set Key to Internal.");
    // The card's edge, in the Sidechain's teal, at its top centre.
    const auto image = render (view);
    bool edge = false;
    for (int y = centre.y - 24; y < centre.y - 16; ++y)
        if (const auto p = image.getPixelAt (centre.x, y); p.getGreen() > p.getRed() + 30 && p.getBlue() > p.getRed() + 30)
            edge = true;
    CHECK (edge);
    view.setMessage ({});
    CHECK (view.message().isEmpty());
}

TEST_CASE ("A Time-effect View's covered bottom tells the view once per change, and the message card sits at the open area's centre")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    // (a) a fresh view has nothing covered and has not been told.
    CHECK (view.coveredBottom() == 0);
    CHECK (view.openArea() == view.getLocalBounds().toFloat());
    CHECK (view.openAreaChanges == 0);
    // (b) a new bottom stores it, tells the view once and repaints.
    auto& repaints = harness::countRepaintsOf (view);
    view.setCoveredBottom (100);
    CHECK (view.openAreaChanges == 1);
    CHECK (view.coveredBottom() == 100);
    CHECK (repaints.count > 0);
    // (c) the same bottom again: no telling, no repaint.
    const int before = repaints.count;
    view.setCoveredBottom (100);
    CHECK (view.openAreaChanges == 1);
    CHECK (repaints.count == before);
    view.setCachedComponentImage (nullptr);
    // The card in the open area: where the message is drawn, empty versus set.
    const auto cardWhere = [&]() {
        view.setMessage ({});
        const auto without = render (view);
        view.setMessage (TimeEffectView::missingSidechainText);
        const auto with = render (view);
        juce::Rectangle<int> drawn;
        for (int y = 0; y < with.getHeight(); ++y)
            for (int x = 0; x < with.getWidth(); ++x)
                if (with.getPixelAt (x, y) != without.getPixelAt (x, y))
                    drawn = drawn.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : drawn.getUnion ({ x, y, 1, 1 });
        return drawn;
    };
    // (d) with 100 px covered, the card sits at the open area's centre: (420 - 100) / 2 = 160 down.
    const auto card = cardWhere();
    REQUIRE_FALSE (card.isEmpty());
    CHECK (std::abs (card.getCentreY() - 160) <= 1);
    CHECK (std::abs (card.getCentreX() - 450) <= 1);
    CHECK (std::abs (card.getHeight() - 40) <= 2);
    // (e) uncovering tells the view again, and the card goes back to the whole view's centre.
    view.setCoveredBottom (0);
    CHECK (view.openAreaChanges == 2);
    const auto centred = cardWhere();
    CHECK (std::abs (centred.getCentreY() - 210) <= 1);
}

TEST_CASE ("A handle's drag is one undo step through the kit's shared drag: Shift a quarter as far, a double-click its default")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    auto& decay = view.decay;
    REQUIRE_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-40.0, 1.0e-4));
    const auto at = decay.centre() - decay.getPosition().toFloat();

    // Up 20 px: 10 dB more, one step.
    int steps = host.undoSteps();
    drag (decay, at, { 0.0f, -20.0f });
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-30.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);
    CHECK_FALSE (decay.isDragged());

    // With Shift, a quarter as far.
    drag (decay, at, { 0.0f, -20.0f }, juce::ModifierKeys::shiftModifier);
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-27.5, 0.01));

    // The second press of a double-click returns the default, as one step; a drag from it carries on from there.
    steps = host.undoSteps();
    drag (decay, at, {}, {}, 1);
    drag (decay, at, { 0.0f, -4.0f }, {}, 2);
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-38.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);

    decay.mouseDoubleClick (harness::mouseEvent (decay, at, juce::ModifierKeys::rightButtonModifier, at, 2));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-38.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);

    // A double-click the release left alone returns the default, one step; at its default, it changes nothing.
    steps = host.undoSteps();
    decay.mouseDoubleClick (harness::mouseEvent (decay, at, juce::ModifierKeys::leftButtonModifier));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-40.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);
    decay.mouseDoubleClick (harness::mouseEvent (decay, at, juce::ModifierKeys::leftButtonModifier));
    CHECK (host.undoSteps() == steps + 1);

    // Sideways for the Time handle: right 50 px is 5 dB of Gain.
    auto& time = view.time;
    drag (time, time.centre() - time.getPosition().toFloat(), { 50.0f, 0.0f });
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (5.0, 0.01));
}

TEST_CASE ("A handle that also drags another moves both from one press: its own axis for it, the other's for the other")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    auto& time = view.time;
    auto& decay = view.decay;
    time.alsoDrags (&decay);
    CHECK (time.alsoDragged() == &decay);
    CHECK (time.getMouseCursor() == juce::MouseCursor::UpDownLeftRightResizeCursor);
    int grabs = 0, letGoes = 0;
    decay.onGrab = [&] { ++grabs; };
    decay.onLetGo = [&] { ++letGoes; };

    // Right 50 px and up 20: 5 dB of Gain (Time's, sideways) and 10 dB of Threshold (Decay's, up), one step.
    const int steps = host.undoSteps();
    drag (time, time.centre() - time.getPosition().toFloat(), { 50.0f, -20.0f });
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (5.0, 0.01));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-30.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);
    CHECK (grabs == 1);
    CHECK (letGoes == 1);
    CHECK_FALSE (decay.isDragged());

    // The other stays a handle of its own: a drag on it moves only it.
    drag (decay, decay.centre() - decay.getPosition().toFloat(), { 30.0f, -10.0f });
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (5.0, 0.01));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-25.0, 0.01));

    // Undone, it drags only its own, along one axis.
    time.alsoDrags (nullptr);
    CHECK (time.getMouseCursor() == juce::MouseCursor::LeftRightResizeCursor);
    drag (time, time.centre() - time.getPosition().toFloat(), { 10.0f, -20.0f });
    CHECK_THAT (host.value (TestProcessor::gainId), WithinAbs (6.0, 0.01));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-25.0, 0.01));
}

TEST_CASE ("A handle that moves under the pointer as its value changes keeps to the pointer, and a press on the view reaches the handle under it")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    auto& decay = view.decay;
    // A view that places the handle where its value now stands: 2 px higher for each dB, so it rises faster than the
    // pointer that drags it.
    decay.onValueChange = [&] { decay.place ({ view.getWidth() * 0.5f, 120.0f - static_cast<float> (decay.getValue() + 40.0) * 2.0f }); };
    const auto pressed = decay.centre(); // in the view
    const auto held = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    // Each event as JUCE sends it: in the handle's own pixels, where the handle is now.
    const auto event = [&] (juce::Point<float> inView, juce::ModifierKeys mods) {
        const auto at = decay.getPosition().toFloat();
        return harness::mouseEvent (decay, inView - at, mods, pressed - at);
    };
    decay.mouseDown (event (pressed, held));
    for (int step = 1; step <= 4; ++step)
    {
        // The pointer 5 px higher each time: 2.5 dB a step, wherever the handle has moved.
        decay.mouseDrag (event (pressed.translated (0.0f, -5.0f * static_cast<float> (step)), held));
        CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-40.0 + 2.5 * step, 0.01));
    }
    decay.mouseUp (event (pressed.translated (0.0f, -20.0f), {}));
    // 10 dB higher: the handle stands 20 px above where it was pressed, ahead of the pointer.
    CHECK_THAT (decay.centre().y, WithinAbs (pressed.y - 20.0f, 0.5));

    // A press on the view itself, at a handle, drags that handle; anywhere else the view lets it through.
    host.set (TestProcessor::thresholdId, -40.0f);
    host.settle();
    const auto at = decay.centre();
    CHECK (view.hitTest (juce::roundToInt (at.x), juce::roundToInt (at.y)));
    CHECK (view.handleAt (at) == &decay);
    const int steps = host.undoSteps();
    drag (view, at, { 0.0f, -10.0f });
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-35.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);
    view.mouseDoubleClick (harness::mouseEvent (view, decay.centre(), held));
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-40.0, 0.01));
    CHECK_FALSE (view.hitTest (view.getWidth() - 40, view.getHeight() - 60));
    CHECK (view.handleAt ({ static_cast<float> (view.getWidth() - 40), static_cast<float> (view.getHeight() - 60) }) == nullptr);
    // Its switch takes presses.
    const auto sw = view.viewSwitch().getBounds().getCentre();
    CHECK (view.hitTest (sw.x, sw.y));
    // A hidden handle takes none.
    decay.setVisible (false);
    CHECK_FALSE (view.hitTest (juce::roundToInt (decay.centre().x), juce::roundToInt (decay.centre().y)));
    CHECK (view.handleAt (decay.centre()) == nullptr);
    // Where two handles overlap, the later one takes the press.
    decay.setVisible (true);
    view.time.place (decay.centre());
    CHECK (view.handleAt (decay.centre()) == &view.time);
}

TEST_CASE ("A screen reader skips the view and reads its switch's views and its handles, each a slider titled as the plugin says with its parameter's value")
{
    Editor host;
    auto& view = host.add ({ "Tail", "Room", "Field" });
    host.settle();
    REQUIRE (view.getAccessibilityHandler() != nullptr);
    CHECK (view.getAccessibilityHandler()->getRole() == juce::AccessibilityRole::ignored);

    auto* segment = view.viewSwitch().segment (1).getAccessibilityHandler();
    REQUIRE (segment != nullptr);
    CHECK (segment->getTitle() == "Room");

    auto* decay = view.decay.getAccessibilityHandler();
    REQUIRE (decay != nullptr);
    CHECK (decay->getRole() == juce::AccessibilityRole::slider);
    CHECK (decay->getTitle() == "Decay");
    REQUIRE (decay->getValueInterface() != nullptr);
    CHECK (decay->getValueInterface()->getCurrentValueAsString() == juce::String::fromUTF8 ("\xe2\x88\x92" "40.0 dB"));
    host.set (TestProcessor::thresholdId, -12.5f);
    host.settle();
    CHECK (decay->getValueInterface()->getCurrentValueAsString() == juce::String::fromUTF8 ("\xe2\x88\x92" "12.5 dB"));
    // Set from the screen reader, as one undo step.
    const int steps = host.undoSteps();
    decay->getValueInterface()->setValue (-20.0);
    CHECK_THAT (host.value (TestProcessor::thresholdId), WithinAbs (-20.0, 0.01));
    CHECK (host.undoSteps() == steps + 1);

    auto* time = view.time.getAccessibilityHandler();
    REQUIRE (time != nullptr);
    CHECK (time->getTitle() == "Time");
    CHECK (time->getValueInterface()->getCurrentValueAsString() == "0.00 dB");
    // Tab reaches the switch's views and each handle; a handle taken out of the screen reader's view (a second arrow on
    // the same setting) is gone from it.
    CHECK (view.decay.getWantsKeyboardFocus());
    view.time.setAccessible (false);
    CHECK (view.time.getAccessibilityHandler() == nullptr);
    // Re-attached to another parameter, it keeps its title.
    view.decay.attachTo (host.parameter (TestProcessor::depthId));
    CHECK (view.decay.getTitle() == "Decay");
    CHECK (&view.decay.parameter() == &host.parameter (TestProcessor::depthId));
    CHECK_THAT (view.decay.getValue(), WithinAbs (40.0, 1.0e-4));
}

TEST_CASE ("The Field floor maps depth and pan onto the view in perspective, time onto depth, and a Width arrow's drag outwards wider")
{
    FieldFloor floor;
    floor.setArea ({ 0.0f, 0.0f, 1000.0f, 400.0f });
    // The front centre is at the floor's bottom (8 px over the view's) in the middle.
    CHECK (floor.point (0.0, 0.0) == juce::Point<float> (500.0f, 392.0f));
    // The horizon: 4% of the floor's height and 30 px down.
    const float horizon = 0.04f * 392.0f + 30.0f;
    CHECK_THAT (floor.point (1.0e9, 0.0).y, WithinAbs (horizon, 1.0e-3));
    // Pan 1 at the front is 46% of the width out; at depth 1, half as far out and half as far down from the horizon.
    CHECK_THAT (floor.point (0.0, 1.0).x, WithinAbs (500.0 + 460.0, 1.0e-3));
    CHECK_THAT (floor.point (1.0, -1.0).x, WithinAbs (500.0 - 230.0, 1.0e-3));
    CHECK_THAT (floor.point (1.0, 0.0).y, WithinAbs (horizon + (392.0f - horizon) / 2.0f, 1.0e-3));
    CHECK_THAT (FieldFloor::scaleOf (0.0), WithinAbs (1.0, 1.0e-12));
    CHECK_THAT (FieldFloor::scaleOf (3.0), WithinAbs (0.25, 1.0e-12));
    // scaleAt reads a depth's scale back from its height.
    for (const double depth : { 0.0, 0.6, 2.0, 9.0 })
        CHECK_THAT (floor.scaleAt (floor.point (depth, 0.3).y), WithinAbs (FieldFloor::scaleOf (depth), 1.0e-5));

    // A time stands at a depth in proportion to it.
    floor.setTimeScale (0.5, 0.6);
    CHECK_THAT (floor.depthOf (0.5), WithinAbs (0.6, 1.0e-12));
    CHECK_THAT (floor.depthOf (1.25), WithinAbs (1.5, 1.0e-12));

    // The input puck and its size; the Width arrows 120 px in from the edges and 30 px up, each grabbed over its length.
    CHECK (floor.inputPoint().getDistanceFrom ({ 500.0f, 358.0f }) < 1.0e-3f);
    CHECK_THAT (FieldFloor::inputRadius (-100.0), WithinAbs (18.0, 1.0e-6));
    CHECK_THAT (FieldFloor::inputRadius (0.0), WithinAbs (30.0, 1.0e-6));
    CHECK (floor.widthArrow (false).getDistanceFrom ({ 120.0f, 370.0f }) < 1.0e-3f);
    CHECK (floor.widthArrow (true).getDistanceFrom ({ 880.0f, 370.0f }) < 1.0e-3f);
    CHECK (floor.widthGrab (true).contains (898.0f, 370.0f));

    // Outwards wider: the right arrow dragged right, the left one left, by the whole range over the throw.
    const juce::Range<double> range { 0.0, 200.0 };
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, 50.0f, false, true, range, 200.0f), WithinAbs (150.0, 1.0e-9));
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, -50.0f, false, false, range, 200.0f), WithinAbs (150.0, 1.0e-9));
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, -50.0f, false, true, range, 200.0f), WithinAbs (50.0, 1.0e-9));
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, 50.0f, true, true, range, 200.0f), WithinAbs (112.5, 1.0e-9));
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, 900.0f, false, true, range, 200.0f), WithinAbs (200.0, 1.0e-9));
    CHECK_THAT (FieldFloor::widthDraggedBy (100.0, 900.0f, false, false, range, 200.0f), WithinAbs (0.0, 1.0e-9));

    // Depth marks read in ms and s.
    CHECK (FieldFloor::timeText (0.05) == "50 ms");
    CHECK (FieldFloor::timeText (0.25) == "250 ms");
    CHECK (FieldFloor::timeText (1.0) == "1 s");
    CHECK (FieldFloor::timeText (1.5) == "1.5 s");
}

TEST_CASE ("The Field floor draws its marks until they are too far to read, leaving out a label that would crowd another or lie under a pill")
{
    FieldFloor floor;
    floor.setArea ({ 0.0f, 0.0f, 900.0f, 400.0f });
    floor.setTimeScale (0.05, 0.35);
    const auto labelLit = [&] (const std::vector<FieldFloor::Mark>& marks, std::optional<float> clear, double depth) {
        const auto image = harness::paintImage (900, 400, [&] (juce::Graphics& g) { floor.paintDepthMarks (g, marks, clear); });
        const auto right = floor.point (depth, 1.6);
        const auto x = static_cast<int> (std::min (right.x + 6.0f, 900.0f - 90.0f));
        for (int y = static_cast<int> (right.y) - 8; y < static_cast<int> (right.y) + 8; ++y)
            for (int xx = x; xx < x + 84; ++xx)
                if (image.getPixelAt (xx, y).getAlpha() > 30)
                    return true;
        return false;
    };
    const std::vector<FieldFloor::Mark> marks { { floor.depthOf (0.05), "50 ms" }, { floor.depthOf (0.1), "100 ms" }, { floor.depthOf (1.0), "1 s" },
                                                { 60.0, "too far" } };
    CHECK (labelLit (marks, {}, marks[0].depth));
    CHECK (labelLit (marks, {}, marks[2].depth));
    CHECK_FALSE (labelLit (marks, {}, 60.0));
    // A label lying across a pill's height is left out.
    CHECK_FALSE (labelLit (marks, floor.point (marks[0].depth, 1.6).y, marks[0].depth));
}

TEST_CASE ("The Input History keeps each reading with its age, newest last, for as long and as many as it keeps, and bins them by age")
{
    InputHistory history (1.0, 5);
    history.add (-20.0, -30.0, 0.0);
    history.add (-10.0, -40.0, 0.25);
    REQUIRE (history.readings().size() == 2);
    CHECK_THAT (history.readings()[0].age, WithinAbs (0.25, 1.0e-12));
    CHECK_THAT (history.readings()[1].age, WithinAbs (0.0, 1.0e-12));
    CHECK_THAT (history.readings()[1].inputDb, WithinAbs (-10.0, 1.0e-12));
    CHECK_THAT (history.readings()[1].keyDb, WithinAbs (-40.0, 1.0e-12));
    // The input with the meter ballistics: at once up, then 20 dB/s down.
    CHECK_THAT (history.shownInputDb(), WithinAbs (-10.0, 1.0e-12));
    history.add (-90.0, -90.0, 0.5);
    CHECK_THAT (history.shownInputDb(), WithinAbs (-20.0, 1.0e-9));

    // Older than a second goes; so does the oldest past five.
    history.add (-90.0, -90.0, 0.3);
    CHECK (history.readings().size() == 3);
    CHECK_THAT (history.readings().front().inputDb, WithinAbs (-10.0, 1.0e-12));
    for (int i = 0; i < 6; ++i)
        history.add (-50.0, -50.0, 0.01);
    CHECK (history.readings().size() == 5);

    // Sound a view still shows: within a span, over a level.
    InputHistory hits (5.0, 100);
    hits.add (-6.0, -80.0, 0.0);
    hits.add (-80.0, -80.0, 1.0);
    hits.add (-80.0, -20.0, 1.0);
    CHECK (hits.hasSound (2.5, -60.0));
    CHECK_FALSE (hits.hasSound (1.5, -10.0));
    CHECK (hits.hasSound (0.5, -30.0)); // the key, just read
    // Binned over 4 s in 4 bins: the hit 2 s old in the third, the key in the first, the rest at the floor.
    std::array<double, 4> input {}, key {};
    hits.bin (4.0, input, key);
    CHECK_THAT (input[2], WithinAbs (-6.0, 1.0e-12));
    CHECK_THAT (input[0], WithinAbs (-80.0, 1.0e-12));
    CHECK_THAT (key[0], WithinAbs (-20.0, 1.0e-12));
    CHECK_THAT (input[3], WithinAbs (plugkit::levelFloorDb, 1.0e-12));
}

// The Input History at its edges: a reading exactly as old as it keeps stays, a level exactly at the line is not
// sound, a reading exactly a span old is binned at the clamp, and input and key spans of different sizes leave
// every bin at the floor.
TEST_CASE ("The Input History at its edges: a reading exactly as old as it keeps stays, a level exactly at the line is not sound, and a reading exactly a span old is binned")
{
    // Age: the front is exactly a second old and stays (>, not >=).
    InputHistory h (1.0, 10);
    h.add (-10, -10, 0.0);
    h.add (-20, -20, 0.5);
    h.add (-30, -30, 0.5);
    REQUIRE (h.readings().size() == 3);
    CHECK_THAT (h.readings().front().age, WithinAbs (1.0, 1.0e-12));
    CHECK_THAT (h.readings().front().inputDb, WithinAbs (-10.0, 1.0e-12));
    h.add (-40, -40, 0.25);
    CHECK (h.readings().size() == 3);
    CHECK_THAT (h.readings().front().inputDb, WithinAbs (-20.0, 1.0e-12));

    // Sound: a reading exactly withinSeconds old counts (<=); a level exactly at the line does not (>),
    // for the input and the key alike.
    InputHistory s (5.0, 100);
    s.add (-30.0, -80.0, 0.0);
    s.add (-80.0, -80.0, 0.5);
    CHECK (s.hasSound (0.5, -60.0));
    CHECK_FALSE (s.hasSound (0.25, -60.0));
    CHECK_FALSE (s.hasSound (1.0, -30.0));
    CHECK (s.hasSound (1.0, -31.0));
    InputHistory k (5.0, 100);
    k.add (-80.0, -30.0, 0.0);
    CHECK_FALSE (k.hasSound (1.0, -30.0));
    CHECK (k.hasSound (1.0, -31.0));

    // Binned over 2 s in 4 bins: the 2.0 s, 1.875 s and 1.75 s readings share the last bin (the clamp),
    // the 2.5 s one is left out, and the loudest input and key in a bin come from different readings.
    InputHistory b (10.0, 100);
    b.add (-1.0, -1.0, 0.0);
    b.add (-6.0, -70.0, 0.5);
    b.add (-40.0, -15.0, 0.125);
    b.add (-50.0, -50.0, 0.125);
    b.add (-80.0, -80.0, 1.75);
    std::array<double, 4> bi {}, bk {};
    b.bin (2.0, bi, bk);
    CHECK_THAT (bi[3], WithinAbs (-6.0, 1.0e-12));
    CHECK_THAT (bk[3], WithinAbs (-15.0, 1.0e-12));
    CHECK_THAT (bi[0], WithinAbs (-80.0, 1.0e-12));
    CHECK_THAT (bk[0], WithinAbs (-80.0, 1.0e-12));
    CHECK_THAT (bi[1], WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK_THAT (bi[2], WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK_THAT (bk[1], WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK_THAT (bk[2], WithinAbs (plugkit::levelFloorDb, 1.0e-12));

    // Sizes: input and key spans of different sizes leave every entry at the floor.
    std::array<double, 4> si {};
    std::array<double, 3> sk {};
    b.bin (2.0, si, sk);
    for (const auto v : si) CHECK_THAT (v, WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    for (const auto v : sk) CHECK_THAT (v, WithinAbs (plugkit::levelFloorDb, 1.0e-12));
}

// A view that fills its whole picture white and paints one red square over the fades at its left edge, in a window
// as a plugin's editor shell has (the component the shell draws the window's background over).
class FilledView final : public TimeEffectView
{
public:
    FilledView() : TimeEffectView ("Filled", { "Tail", "Field" }) {}
    void paintView (juce::Graphics& g) override { g.fillAll (juce::Colours::white); }
    void paintOverFades (juce::Graphics& g) override
    {
        g.setColour (juce::Colours::red);
        g.fillRect (juce::Rectangle<int> (0, getHeight() / 2, 6, 6));
    }
};

TEST_CASE ("A Time-effect View has no well and no outline: its picture dissolves into the window at its edges, and what it paints over the fades stays crisp")
{
    harness::OpenEditor<TestProcessor> host;
    juce::Component window;
    host.editor->addAndMakeVisible (window);
    window.setBounds (host.editor->getLocalBounds());
    FilledView view;
    window.addAndMakeVisible (view);
    view.setBounds (40, 40, 600, 300);
    const auto image = render (view);
    const int middle = view.getHeight() / 2;
    // White in the middle, and not at any edge: the picture dissolves there, with no hairline drawn round it.
    CHECK (image.getPixelAt (view.getWidth() / 2, middle).getBrightness() > 0.95f);
    for (const auto at : { juce::Point<int> (view.getWidth() - 1, middle), juce::Point<int> (view.getWidth() / 2, view.getHeight() - 1),
                           juce::Point<int> (view.getWidth() / 2 + 40, 0) })
        CHECK (image.getPixelAt (at.x, at.y).getBrightness() < 0.2f);
    // Fading in over the fade's distance.
    CHECK (image.getPixelAt (static_cast<int> (TimeEffectView::edgeFades.left) / 2, middle).getBrightness() < image.getPixelAt (view.getWidth() / 2, middle).getBrightness());
    // The square over the fades, at the very edge, stays red.
    CHECK (near (image.getPixelAt (1, middle + 2), juce::Colours::red, 8));
    window.removeChildComponent (&view);
    host.editor->removeChildComponent (&window);
}

TEST_CASE ("A Time-effect View's hints show while the pointer is over it or it has keyboard focus, and fade away after")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    juce::Point<int> pointer = view.getScreenBounds().getBottomRight() + juce::Point<int> (40, 40);
    view.pointerOnScreen = [&pointer] { return pointer; };

    // Away from it, nothing shows.
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 0.0f);

    // Over it, empty ground included (the frame lets presses through there), they fade in.
    pointer = view.getScreenBounds().getCentre();
    view.updateHints();
    CHECK (staple::Tween::numberEasing() > 0);
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 1.0f);

    // Away again, they fade out.
    pointer = view.getScreenBounds().getTopLeft() - juce::Point<int> (10, 10);
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 0.0f);

    // Keyboard focus on a handle shows them, for someone who doesn't use the mouse.
    view.decay.grabKeyboardFocus();
    if (view.decay.hasKeyboardFocus (false))
    {
        view.updateHints();
        harness::settleAnimations();
        CHECK (view.hintAlpha() == 1.0f);
    }

    // On the editor's tick it reads the pointer by itself.
    view.decay.giveAwayKeyboardFocus();
    pointer = view.getScreenBounds().getCentre();
    CHECK (host.settleUntil ([&view] { return view.hintAlpha() == 1.0f; }));
}

TEST_CASE ("The Field floor draws \"your input\", the Width arrows and L and R at the hints' fade, with a lit arrow at full strength")
{
    FieldFloor floor;
    floor.setArea ({ 0.0f, 0.0f, 900.0f, 420.0f });
    floor.setTimeScale (0.05, 0.35);
    const auto front = floor.inputPoint();
    const auto under = juce::Rectangle<float> (front.x - 50.0f, front.y + FieldFloor::inputRadius (-60.0) + 2.0f, 100.0f, 14.0f).toNearestInt();
    const auto corners = juce::Rectangle<int> (10, 380, 40, 30);
    const auto readout = juce::Rectangle<float> (120.0f, 32.0f).withCentre (floor.widthArrow (false).translated (0.0f, -22.0f)).toNearestInt();
    const auto drawn = [&floor] (float hints, bool lit) {
        return harness::paintImage (900, 420, [&] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            floor.paintInput (g, -60.0, hints);
            floor.paintWidth (g, lit, false, colour::curveMain, hints);
        });
    };
    const auto shown = drawn (1.0f, false), hidden = drawn (0.0f, false), held = drawn (0.0f, true);
    CHECK (litPixels (shown, under) > 0);
    CHECK (litPixels (hidden, under) == 0);
    CHECK (litPixels (shown, corners) > 0);
    CHECK (litPixels (hidden, corners) == 0);
    CHECK (litPixels (hidden, readout) == 0);
    // The overlay owns the value, so the floor itself paints no duplicate caption.
    CHECK (litPixels (held, readout) == 0);
    CHECK (litPixels (held, floor.widthGrab (false).toNearestInt()) > 0);
}

TEST_CASE ("The Field floor's hints at their edges: each arrow at rest fades, a lit one stays, R fades and the arrows show by default")
{
    FieldFloor floor;
    floor.setArea ({ 0.0f, 0.0f, 900.0f, 420.0f });
    floor.setTimeScale (0.05, 0.35);
    const auto leftArrow = juce::Rectangle<int> (100, 384, 40, 12);
    const auto rightArrow = juce::Rectangle<int> (760, 384, 40, 12);
    const auto rCorner = juce::Rectangle<int> (850, 380, 40, 30);
    const auto readout = juce::Rectangle<float> (120.0f, 32.0f).withCentre (floor.widthArrow (false).translated (0.0f, -22.0f)).toNearestInt();
    const auto drawn = [&floor] (float hints, bool leftLit, bool rightLit) {
        return harness::paintImage (900, 420, [&] (juce::Graphics& g) {
            g.fillAll (colour::bg0);
            floor.paintInput (g, -60.0, hints);
            floor.paintWidth (g, leftLit, rightLit, colour::curveMain, hints);
        });
    };
    // At full hints, nothing lit: both arrows and R show.
    const auto shown = drawn (1.0f, false, false);
    CHECK (litPixels (shown, leftArrow) > 0);
    CHECK (litPixels (shown, rightArrow) > 0);
    CHECK (litPixels (shown, rCorner) > 0);
    // Faded to nothing, neither arrow stays and neither corner shows.
    const auto hidden = drawn (0.0f, false, false);
    CHECK (litPixels (hidden, leftArrow) == 0);
    CHECK (litPixels (hidden, rightArrow) == 0);
    CHECK (litPixels (hidden, rCorner) == 0);
    // The right arrow lit alone: it stays whole, the left one stays dark and has no caption.
    const auto held = drawn (0.0f, false, true);
    CHECK (litPixels (held, rightArrow) > 0);
    CHECK (litPixels (held, leftArrow) == 0);
    CHECK (litPixels (held, readout) == 0);
    // Whole by default, no hints argument: the floor draws its hints at 1.
    const auto whole = harness::paintImage (900, 420, [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        floor.paintInput (g, -60.0);
        floor.paintWidth (g, false, false, colour::curveMain);
    });
    CHECK (litPixels (whole, leftArrow) > 0);
    CHECK (litPixels (whole, rCorner) > 0);
}

TEST_CASE ("A Time-effect View shows no hints while hidden, and counts the pointer on its edge pixel as over it")
{
    Editor host;
    auto& view = host.add ({ "Trail", "Field" });
    host.settle();
    juce::Point<int> pointer = view.getScreenBounds().getCentre();
    view.pointerOnScreen = [&pointer] { return pointer; };
    // Hidden, the hints show nothing even with the pointer over the view's centre; shown again, they fade in.
    view.setVisible (false);
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 0.0f);
    view.setVisible (true);
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 1.0f);
    // One pixel left of the view's top-left corner is not over it; the corner pixel itself is.
    pointer = view.getScreenBounds().getTopLeft() - juce::Point<int> (1, 0);
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 0.0f);
    pointer = view.getScreenBounds().getTopLeft();
    view.updateHints();
    harness::settleAnimations();
    CHECK (view.hintAlpha() == 1.0f);
}

TEST_CASE ("The Time-effect View's snapshots: two views, three views, Freeze on and off, and the Field floor with a reverb's scene", "[.screens]")
{
    Editor host;
    auto& two = host.add ({ "Trail", "Field" }, { 0, 0, 1050, 400 });
    two.setStateWords ("Echoing", "Frozen");
    two.setFrozenCaption (juce::String::fromUTF8 ("FROZEN \xc2\xb7 THE ECHOES HOLD"));
    host.settle();
    harness::writeSnapshot (render (two), "time-effect-view-two-views");
    two.setFrozen (true);
    harness::writeSnapshot (render (two), "time-effect-view-two-views-frozen");
    two.setVisible (false);

    auto& three = host.add ({ "Tail", "Room", "Field" }, { 0, 0, 1050, 400 });
    three.setCornerName ("Room");
    host.settle();
    harness::writeSnapshot (render (three), "time-effect-view-three-views");
    three.setView (2);
    harness::writeSnapshot (render (three), "field-floor-scene");
    // With the pointer over it, the floor's hints show.
    three.pointerOnScreen = [&three] { return three.getScreenBounds().getCentre(); };
    three.updateHints();
    harness::settleAnimations();
    harness::writeSnapshot (render (three), "field-floor-scene-hovered");
    three.pointerOnScreen = [&three] { return three.getScreenBounds().getBottomRight() + juce::Point<int> (50, 50); };
    three.updateHints();
    harness::settleAnimations();
    three.setFrozen (true);
    harness::writeSnapshot (render (three), "field-floor-scene-frozen");
    three.setFrozenCaption (juce::String::fromUTF8 ("FROZEN \xc2\xb7 HOLDING THE TAIL"));
    three.setCaptionPlace (TimeEffectView::CaptionPlace::bottomRight);
    harness::writeSnapshot (render (three), "time-effect-view-caption-bottom-right");
    three.setCaptionPlace (TimeEffectView::CaptionPlace::top);
    three.setFrozen (false);
    three.setView (0);
    three.setMessage (TimeEffectView::missingSidechainText);
    harness::writeSnapshot (render (three), "time-effect-view-missing-sidechain");
}

TEST_CASE ("Delay controls: the Time hint names the side in Dual, Cross in Ping-Pong, and Spread otherwise")
{
    const juce::String left = "Turn Time to change Left only. Tap tempo sets both channels.";
    const juce::String right = "Turn Time to change Right only. Tap tempo sets both channels.";
    const juce::String cross = "Set the repeat interval. Turn the outer ring for Cross to send repeats to the opposite side.";
    const juce::String help = plugkit::ui::delay::timeHelp;
    CHECK (juce::String (plugkit::ui::delay::timeHint (true, false, false)) == left);
    CHECK (juce::String (plugkit::ui::delay::timeHint (true, false, true)) == left);
    CHECK (juce::String (plugkit::ui::delay::timeHint (true, true, false)) == right);
    CHECK (juce::String (plugkit::ui::delay::timeHint (true, true, true)) == right);
    CHECK (juce::String (plugkit::ui::delay::timeHint (false, false, false)) == help);
    CHECK (juce::String (plugkit::ui::delay::timeHint (false, false, true)) == cross);
    CHECK (juce::String (plugkit::ui::delay::timeHint (false, true, false)) == help);
    CHECK (juce::String (plugkit::ui::delay::timeHint (false, true, true)) == cross);
}

TEST_CASE ("Delay controls: each mode shows and enables its own ring, and Start Side shows only in Ping-Pong")
{
    Editor host;
    staple::Wheel wheel (host.parameter (TestProcessor::gainId), "Time");
    staple::ParameterRing spread (wheel.knob(), host.parameter (TestProcessor::mixId));
    staple::ParameterRing cross (wheel.knob(), host.parameter (TestProcessor::depthId));
    host.editor->addAndMakeVisible (wheel);
    wheel.setBounds (20, 20, wheel.idealWidth(), wheel.idealHeight());
    host.settle();

    // Single: the spread ring is on the wheel and in hairline; cross is disabled and not on the wheel.
    plugkit::ui::delay::selectRing (wheel, spread, cross, true, false);
    CHECK (spread.getParentComponent() == &wheel);
    CHECK (spread.isVisible());
    CHECK (spread.isEnabled());
    CHECK (spread.getStyle() == staple::ParameterRing::Style::hairline);
    CHECK (! cross.isEnabled());
    CHECK (cross.getParentComponent() != &wheel);

    // Ping-Pong: cross takes the wheel, spread hides and disables.
    plugkit::ui::delay::selectRing (wheel, spread, cross, false, true);
    CHECK (cross.getParentComponent() == &wheel);
    CHECK (cross.isVisible());
    CHECK (cross.isEnabled());
    CHECK (cross.getStyle() == staple::ParameterRing::Style::hairline);
    CHECK (! spread.isVisible());
    CHECK (! spread.isEnabled());

    // Back to Single: spread shows and enables again; cross hides and disables.
    plugkit::ui::delay::selectRing (wheel, spread, cross, true, false);
    CHECK (spread.getParentComponent() == &wheel);
    CHECK (spread.isVisible());
    CHECK (spread.isEnabled());
    CHECK (! cross.isVisible());
    CHECK (! cross.isEnabled());

    // Dual: spread stays visible but disabled; cross hidden and disabled.
    plugkit::ui::delay::selectRing (wheel, spread, cross, false, false);
    CHECK (spread.isVisible());
    CHECK (! spread.isEnabled());
    CHECK (! cross.isVisible());
    CHECK (! cross.isEnabled());

    // Calling Single twice in a row changes nothing between the calls.
    plugkit::ui::delay::selectRing (wheel, spread, cross, true, false);
    const auto visible = spread.isVisible();
    const auto enabled = spread.isEnabled();
    const auto* parent = spread.getParentComponent();
    plugkit::ui::delay::selectRing (wheel, spread, cross, true, false);
    CHECK (spread.isVisible() == visible);
    CHECK (spread.isEnabled() == enabled);
    CHECK (spread.getParentComponent() == parent);

    // Start Side: visible only in Ping-Pong.
    plugkit::ui::FooterSelector stereo (host.parameter (TestProcessor::placementId), host.processor.editHistory(), "Stereo");
    plugkit::ui::FooterSelector start (host.parameter (TestProcessor::shapeId), host.processor.editHistory(), "Start");
    host.editor->addAndMakeVisible (stereo);
    host.editor->addAndMakeVisible (start);
    stereo.setBounds (20, 520, stereo.getIdealWidth(), 24);
    start.setBounds (20, 560, start.getIdealWidth(), 24);
    host.settle();
    plugkit::ui::delay::showStartSide (stereo, start, false);
    CHECK (! start.isVisible());
    plugkit::ui::delay::showStartSide (stereo, start, true);
    CHECK (start.isVisible());
    start.chip().grabKeyboardFocus();
    if (start.hasKeyboardFocus (true))
    {
        plugkit::ui::delay::showStartSide (stereo, start, false);
        CHECK (stereo.chip().hasKeyboardFocus (false));
    }
}
