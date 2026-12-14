// The Loop-filter Response (plugkit#275): a Time-effect View with a third view, "Loop", drawing a one-pole low-pass
// on plugkit's test processor's Frequency (TestProcessor.h) as a filter in a feedback loop, four passes, with the wet
// spectrum behind and a cutoff handle dragged along Frequency.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/LoopFilterResponse.h"
#include "plugkit/ui/TimeEffectView.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <numbers>

using Catch::Matchers::WithinAbs;
using plugkit::test::TestProcessor;
using plugkit::ui::AnalyzerResolution;
using plugkit::ui::AnalyzerSpectrum;
using plugkit::ui::AnalyzerSpeed;
using plugkit::ui::LoopFilterResponse;
using plugkit::ui::TimeEffectView;

namespace
{

// A one-pole low-pass's magnitude at hz with its cutoff at cutoffHz.
double lowPass (double hz, double cutoffHz) { return 1.0 / std::sqrt (1.0 + (hz / cutoffHz) * (hz / cutoffHz)); }

class LoopView final : public TimeEffectView
{
public:
    explicit LoopView (juce::RangedAudioParameter& frequency)
        : TimeEffectView ("Loop View", { "Trail", "Field", "Loop" }),
          cutoff (frequency),
          tone (addHandle (frequency, "Tone", Handle::Axis::horizontal,
                           [this] (double from, float pixels, bool fine) { return loop.draggedHz (from, pixels, fine); }))
    {
        loop.setResponse ([this] (double hz) { return lowPass (hz, cutoffHz()); }, 4);
        onViewPicked = [this] (int index) { setView (index); };
        setView (2);
        pointerOnScreen = [] { return juce::Point<int> (-10000, -10000); };
        wet.prepare (48000.0, AnalyzerResolution::medium);
        juce::Random random (7);
        std::vector<float> noise (16384);
        for (auto& x : noise)
            x = 0.5f * (random.nextFloat() * 2.0f - 1.0f);
        wet.push (noise.data(), static_cast<int> (noise.size()));
        for (int i = 0; i < 40; ++i)
            wet.update (0.05, AnalyzerSpeed::fast);
    }

    double cutoffHz() const { return cutoff.convertFrom0to1 (cutoff.getValue()); }
    juce::Rectangle<int> area() const { return getLocalBounds().reduced (24, 40); }

    void resized() override
    {
        TimeEffectView::resized();
        loop.setSize (area().getWidth(), area().getHeight());
        placeHandle();
    }
    void placeHandle() { tone.place (area().getPosition().toFloat() + loop.pointOn (cutoffHz())); }

    void paintView (juce::Graphics& g) override
    {
        juce::Graphics::ScopedSaveState state (g);
        g.setOrigin (area().getPosition());
        loop.paint (g, accent(), &wet);
    }
    void paintOverFades (juce::Graphics& g) override
    {
        paintHandle (g, tone);
        paintPill (g, tone.centre(), "Tone " + juce::String (juce::roundToInt (cutoffHz())) + " Hz", tone.isLit());
    }

    juce::RangedAudioParameter& cutoff;
    LoopFilterResponse loop;
    AnalyzerSpectrum wet;
    Handle& tone;
};

struct Editor : harness::OpenEditor<TestProcessor>
{
    Editor()
    {
        view = std::make_unique<LoopView> (parameter (TestProcessor::frequencyId));
        editor->addAndMakeVisible (*view);
        view->setBounds (20, 20, 900, 420);
    }
    ~Editor() { editor->removeChildComponent (view.get()); }
    int undoSteps() { return processor.editHistory().undoSteps(); }

    std::unique_ptr<LoopView> view;
};

void drag (juce::Component& target, juce::Point<float> from, float dx, bool fine = false)
{
    const auto held = fine ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)
                           : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto to = from.translated (dx, 0.0f);
    target.mouseDown (harness::mouseEvent (target, from, held, from));
    target.mouseDrag (harness::mouseEvent (target, to, held, from));
    target.mouseUp (harness::mouseEvent (target, to, {}, from));
}

} // namespace

TEST_CASE ("The Loop-filter Response draws each pass as the one-pass level times the pass, on a log Frequency scale from 20 Hz to 20 kHz")
{
    LoopFilterResponse loop;
    loop.setResponse ([] (double hz) { return lowPass (hz, 1000.0); }, 4);
    loop.setSize (800, 420);
    CHECK (loop.passes() == 4);
    CHECK_THAT (loop.xOf (20.0), WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (loop.xOf (20000.0), WithinAbs (800.0, 1.0e-3));
    CHECK_THAT (loop.hzAt (400.0), WithinAbs (std::sqrt (20.0 * 20000.0), 1.0e-6 * 20000.0));
    // +6 dB at the top, -36 at the bottom.
    CHECK_THAT (loop.yOf (6.0), WithinAbs (0.0, 1.0e-4));
    CHECK_THAT (loop.yOf (-36.0), WithinAbs (420.0, 1.0e-4));
    CHECK_THAT (loop.dbAt (loop.yOf (-12.0)), WithinAbs (-12.0, 1.0e-6));
    // At the cutoff one pass is -3 dB; four are -12.
    CHECK_THAT (loop.passDb (1000.0, 1), WithinAbs (-3.0103, 1.0e-3));
    CHECK_THAT (loop.passDb (1000.0, 4), WithinAbs (-12.0412, 1.0e-3));
    CHECK_THAT (loop.passDb (100.0, 2), WithinAbs (2.0 * loop.passDb (100.0, 1), 1.0e-9));
    // Silence reads a floor, not -inf.
    loop.setResponse ([] (double) { return 0.0; }, 2);
    CHECK (juce::exactlyEqual (loop.passDb (1000.0, 1), -200.0));
    // Passes are held to 1 to 8, and each after the first fainter.
    loop.setResponse ([] (double) { return 1.0; }, 20);
    CHECK (loop.passes() == LoopFilterResponse::mostPasses);
    CHECK (LoopFilterResponse::passAlpha (1) > LoopFilterResponse::passAlpha (2));
    CHECK (LoopFilterResponse::passAlpha (2) > LoopFilterResponse::passAlpha (3));
    CHECK (LoopFilterResponse::passAlpha (8) > 0.0f);
}

TEST_CASE ("The Loop-filter Response's curves run across the picture, each pass lower than the last above the cutoff")
{
    LoopFilterResponse loop;
    loop.setResponse ([] (double hz) { return lowPass (hz, 1000.0); }, 4);
    loop.setSize (800, 420);
    const auto first = loop.passCurve (1).getBounds(), fourth = loop.passCurve (4).getBounds();
    CHECK_THAT (first.getX(), WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (first.getRight(), WithinAbs (800.0, 1.0e-3));
    // The fourth pass falls further: its lowest point is lower (larger y).
    CHECK (fourth.getBottom() > first.getBottom());
    CHECK (fourth.getBottom() <= 424.0f); // held just past the bottom, where the picture clips it
    // The handle sits on the first pass at the cutoff.
    const auto at = loop.pointOn (1000.0);
    CHECK_THAT (at.x, WithinAbs (loop.xOf (1000.0), 1.0e-3));
    CHECK_THAT (at.y, WithinAbs (loop.yOf (-3.0103), 1.0e-2));
    // A drag moves it along Frequency: 100 px right is a factor of 1000^(100/800), a quarter as far while fine.
    CHECK_THAT (loop.draggedHz (1000.0, 100.0f, false), WithinAbs (1000.0 * std::pow (1000.0, 100.0 / 800.0), 0.5));
    CHECK_THAT (loop.draggedHz (1000.0, 100.0f, true), WithinAbs (1000.0 * std::pow (1000.0, 25.0 / 800.0), 0.5));
    CHECK_THAT (loop.draggedHz (1000.0, 5000.0f, false), WithinAbs (20000.0, 1.0e-6));
}

TEST_CASE ("The Loop view's cutoff handle drags its parameter along Frequency as one undo step, and a double-click resets it")
{
    Editor host;
    auto& view = *host.view;
    host.settle();
    REQUIRE (view.viewSwitch().segment (2).getTitle() == "Loop");
    const double before = view.cutoffHz();
    const int steps = host.undoSteps();
    drag (view, view.tone.centre(), 80.0f);
    const double expected = view.loop.draggedHz (before, 80.0f, false);
    CHECK_THAT (view.cutoffHz(), WithinAbs (expected, expected * 0.01));
    CHECK (host.undoSteps() == steps + 1);
    host.processor.editHistory().undo();
    CHECK_THAT (view.cutoffHz(), WithinAbs (before, before * 0.001));

    drag (view, view.tone.centre(), 120.0f);
    view.placeHandle();
    const auto at = view.tone.centre();
    drag (view, at, 0.0f);
    view.mouseDoubleClick (harness::mouseEvent (view, at, {}, at, 2));
    CHECK_THAT (view.cutoffHz(), WithinAbs (before, before * 0.001));
}

TEST_CASE ("The Loop view draws its picture: the wet spectrum, the grid and the passes in the accent")
{
    Editor host;
    auto& view = *host.view;
    host.settle();
    const auto image = harness::paintImage (view.getWidth(), view.getHeight(), [&view] (juce::Graphics& g) {
        g.fillAll (staple::tokens::colour::bg0);
        view.paintEntireComponent (g, true);
    });
    // The first pass at 100 Hz, well under the 1 kHz cutoff: near 0 dB, in the accent.
    const auto area = view.area();
    const auto x = area.getX() + juce::roundToInt (view.loop.xOf (100.0));
    const auto y = area.getY() + juce::roundToInt (view.loop.yOf (view.loop.passDb (100.0, 1)));
    bool accentNear = false;
    for (int dy = -2; dy <= 2; ++dy)
    {
        const auto p = image.getPixelAt (x, y + dy);
        accentNear = accentNear || (p.getRed() > 150 && p.getGreen() > 100 && p.getBlue() < 120);
    }
    CHECK (accentNear);
    harness::writeSnapshot (view, "loop-filter-response");
}
