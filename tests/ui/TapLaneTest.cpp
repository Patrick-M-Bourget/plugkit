// New in plugkit, with the Tap Lane (plugkit#277): a delay's taps on a Time-effect View's Trail, against a processor
// holding maxTaps taps' fraction, level and pan and their Count, as delay1's will.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/TapLane.h"
#include "plugkit/ui/TimeEffectView.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::Tap;
using plugkit::TapPattern;
using plugkit::test::TestProcessor;
using plugkit::ui::TapLane;
using plugkit::ui::TimeEffectView;

namespace
{
namespace colour = staple::tokens::colour;
constexpr int maxTaps = plugkit::maxTaps;

// A delay's taps as host parameters: each tap's fraction of Time (0 to 1, shown as a percent), level (0 to 1, shown
// in dB) and pan (-1 to 1, shown as L, C or R), and the Count playing (0 to maxTaps, from 0).
class TapProcessor final : public juce::AudioProcessor
{
public:
    TapProcessor()
    {
        addParameter (count = new juce::AudioParameterInt ({ "tap_count", 1 }, "Tap Count", 0, maxTaps, 0));
        for (int i = 0; i < maxTaps; ++i)
        {
            const juce::String n (i + 1);
            auto& t = taps[static_cast<std::size_t> (i)];
            t.fraction = new juce::AudioParameterFloat ({ "tap" + n + "_fraction", 1 }, "Tap " + n + " Time", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f,
                                                        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                                            [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }));
            t.level = new juce::AudioParameterFloat ({ "tap" + n + "_level", 1 }, "Tap " + n + " Level", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                     juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                                                         return v <= 0.0f ? juce::String ("-inf dB")
                                                                          : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB";
                                                     }));
            t.pan = new juce::AudioParameterFloat ({ "tap" + n + "_pan", 1 }, "Tap " + n + " Pan", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                   juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                                                       const int p = juce::roundToInt (v * 100.0f);
                                                       return p == 0 ? juce::String ("C") : (p < 0 ? "L" : "R") + juce::String (std::abs (p));
                                                   }));
            addParameter (t.fraction);
            addParameter (t.level);
            addParameter (t.pan);
        }
    }

    const juce::String getName() const override { return "Taps"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    std::array<TapLane::TapParameters, maxTaps> taps {};
    juce::AudioParameterInt* count = nullptr;

    void set (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }
    float plain (const juce::RangedAudioParameter& p) const { return p.convertFrom0to1 (p.getValue()); }
};

// The host's edits: how many gestures began, and how many are still open.
struct Gestures final : juce::AudioProcessorListener
{
    int begun = 0, open = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override
    {
        ++begun;
        ++open;
    }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { --open; }
};

// A delay's Trail: the main echoes at the span's two ends, as rings, and the lane between them.
class TrailView final : public TimeEffectView
{
public:
    explicit TrailView (TapProcessor& taps) : TimeEffectView ("Trail View", { "Trail", "Field" }), lane (*this, taps.taps, *taps.count)
    {
        setStateWords ("Echoing", "Frozen");
        pointerOnScreen = [] { return juce::Point<int> (-10000, -10000); };
    }
    ~TrailView() override = default;

    void resized() override
    {
        TimeEffectView::resized();
        lane.setBounds (span().toNearestInt());
    }
    juce::Rectangle<float> span() const { return { 120.0f, 90.0f, 400.0f, 220.0f }; }

    void paintView (juce::Graphics& g) override
    {
        const auto s = span();
        g.setColour (colour::line2);
        g.drawHorizontalLine (static_cast<int> (s.getBottom()), 40.0f, static_cast<float> (getWidth()) - 40.0f);
        // The echoes: full at the left end, fading after each Time, and the taps again, fainter, after the first echo.
        for (int k = 0; k < 3; ++k)
        {
            const float x = s.getX() + s.getWidth() * static_cast<float> (k), level = std::pow (0.6f, static_cast<float> (k));
            g.setColour (accent().withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float> (3.0f, s.getHeight() * level).withPosition (x - 1.5f, s.getBottom() - s.getHeight() * level));
        }
        lane.paintTaps (g);
        lane.paintTapsIn (g, s.translated (s.getWidth(), 0.0f), 0.6f, 0.45f);
    }
    void paintOverFades (juce::Graphics& g) override { lane.paintPill (g); }

    TapLane lane;
};

struct Fixture
{
    harness::OpenEditor<TestProcessor> host;
    TapProcessor taps;
    std::unique_ptr<TrailView> view;

    Fixture()
    {
        view = std::make_unique<TrailView> (taps);
        host.editor->addAndMakeVisible (*view);
        view->setBounds (0, 0, 1000, 380);
    }
    ~Fixture() { host.editor->removeChildComponent (view.get()); }

    TapLane& lane() { return view->lane; }
    // A point in the lane at fraction and level of its span.
    juce::Point<float> at (double fraction, double level)
    {
        return { static_cast<float> (fraction) * static_cast<float> (lane().getWidth()),
                 static_cast<float> (1.0 - level) * static_cast<float> (lane().getHeight()) };
    }
    void three()
    {
        taps.set (*taps.count, 3.0f);
        const std::array<Tap, 3> laid { Tap { 0.25, 0.5, -0.5 }, Tap { 0.5, 0.8, 0.0 }, Tap { 0.75, 0.3, 1.0 } };
        for (std::size_t i = 0; i < laid.size(); ++i)
        {
            taps.set (*taps.taps[i].fraction, static_cast<float> (laid[i].fraction));
            taps.set (*taps.taps[i].level, static_cast<float> (laid[i].level));
            taps.set (*taps.taps[i].pan, static_cast<float> (laid[i].pan));
        }
    }
};

void press (juce::Component& target, juce::Point<float> from, juce::Point<float> delta, juce::ModifierKeys mods = {})
{
    const auto held = mods.withFlags (juce::ModifierKeys::leftButtonModifier);
    target.mouseDown (harness::mouseEvent (target, from, held, from, 1));
    target.mouseDrag (harness::mouseEvent (target, from + delta, held, from, 1));
    target.mouseUp (harness::mouseEvent (target, from + delta, mods, from, 1));
}

void doubleClick (juce::Component& target, juce::Point<float> at)
{
    const auto held = juce::ModifierKeys().withFlags (juce::ModifierKeys::leftButtonModifier);
    target.mouseDoubleClick (harness::mouseEvent (target, at, held, at, 2));
}

juce::Image render (TimeEffectView& view)
{
    return harness::paintImage (view.getWidth(), view.getHeight(), [&view] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        view.paintEntireComponent (g, true);
    });
}

// Whether a pixel is the second colour's teal (green and blue well over red), not the accent's amber or the ground.
bool teal (juce::Colour pixel)
{
    return pixel.getGreen() > pixel.getRed() + 40 && pixel.getBlue() > pixel.getRed() + 30;
}

} // namespace

TEST_CASE ("A Tap Lane stands its playing taps at their fraction of Time and their level, in the second colour, and takes presses only on them and inside its span")
{
    Fixture f;
    f.three();
    auto& lane = f.lane();
    CHECK (lane.count() == 3);
    // Tap 2: half way along the span, 80 % up it.
    const auto top = lane.topOf (1), foot = lane.footOf (1);
    CHECK_THAT (foot.x, WithinAbs (120.0 + 200.0, 0.01));
    CHECK_THAT (foot.y, WithinAbs (310.0, 0.01));
    CHECK_THAT (top.y, WithinAbs (310.0 - 0.8 * 220.0, 0.01));
    CHECK (lane.tapAt (f.at (0.5, 0.4)) == 1);
    CHECK (lane.tapAt (f.at (0.5 + 4.0 / 400.0, 0.6)) == 1);
    CHECK_FALSE (lane.tapAt (f.at (0.5, 0.95)).has_value()); // above its dot
    CHECK_FALSE (lane.tapAt (f.at (0.4, 0.4)).has_value());
    // A fourth tap, past Count, neither shows nor takes a press.
    f.taps.set (*f.taps.taps[3].fraction, 0.9f);
    CHECK_FALSE (lane.tapAt (f.at (0.9, 0.5)).has_value());

    // The view lets the presses through to the lane inside its span, but not at its ends, where the main echoes are.
    auto& view = *f.view;
    CHECK (view.hitTest (320, 200));
    CHECK_FALSE (view.hitTest (122, 200));
    CHECK_FALSE (view.hitTest (518, 200));
    CHECK_FALSE (view.hitTest (60, 200));

    // Drawn in the second colour, the main echoes in the accent.
    const auto image = render (view);
    CHECK (teal (image.getPixelAt (320, 250)));
    CHECK_FALSE (teal (image.getPixelAt (300, 250)));
    CHECK_FALSE (teal (image.getPixelAt (120, 250))); // the main echo
}

TEST_CASE ("Dragging a tap moves its fraction sideways and its level up and down as one gesture, Shift fine, and Alt turns its pan")
{
    Fixture f;
    f.three();
    auto& lane = f.lane();
    Gestures log;
    f.taps.addListener (&log);

    press (lane, f.at (0.5, 0.5), { 40.0f, -22.0f });
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].fraction), WithinAbs (0.6, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].level), WithinAbs (0.9, 1.0e-4));
    CHECK (log.begun == 2);
    CHECK (log.open == 0);

    press (lane, f.at (0.6, 0.5), { 40.0f, 0.0f }, juce::ModifierKeys::shiftModifier);
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].fraction), WithinAbs (0.625, 1.0e-4));

    // Kept inside the span.
    press (lane, f.at (0.625, 0.5), { 0.0f, -400.0f });
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].level), WithinAbs (1.0, 1.0e-6));

    // Alt: sideways turns the pan alone.
    const auto before = f.taps.plain (*f.taps.taps[1].fraction);
    press (lane, f.at (0.625, 0.5), { -30.0f, 0.0f }, juce::ModifierKeys::altModifier);
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].pan), WithinAbs (-0.3, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].fraction), WithinAbs (before, 1.0e-6));
    CHECK (log.open == 0);

    // The pill names the tap with its parameters' text.
    CHECK (lane.pillText (1) == juce::String::fromUTF8 ("Tap 2 \xc2\xb7 62% \xc2\xb7 0.0 dB \xc2\xb7 L30"));
    f.taps.removeListener (&log);
}

TEST_CASE ("Double-clicking an empty spot adds a tap there, and double-clicking a tap takes it away, each one edit")
{
    Fixture f;
    f.three();
    auto& lane = f.lane();
    Gestures log;
    f.taps.addListener (&log);

    doubleClick (lane, f.at (0.4, 0.6));
    REQUIRE (lane.count() == 4);
    CHECK_THAT (f.taps.plain (*f.taps.taps[3].fraction), WithinAbs (0.4, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[3].level), WithinAbs (0.6, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[3].pan), WithinAbs (0.0, 1.0e-6));
    CHECK (log.open == 0);

    // Tap 1 goes: the others move down one.
    doubleClick (lane, f.at (0.25, 0.25));
    REQUIRE (lane.count() == 3);
    CHECK_THAT (f.taps.plain (*f.taps.taps[0].fraction), WithinAbs (0.5, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].fraction), WithinAbs (0.75, 1.0e-4));
    CHECK_THAT (f.taps.plain (*f.taps.taps[1].pan), WithinAbs (1.0, 1.0e-6));
    CHECK_THAT (f.taps.plain (*f.taps.taps[2].fraction), WithinAbs (0.4, 1.0e-4));
    CHECK (log.open == 0);

    // Never more than maxTaps.
    f.taps.set (*f.taps.count, static_cast<float> (maxTaps));
    CHECK_FALSE (lane.addTap (0.3, 0.3));
    CHECK (lane.count() == maxTaps);
    f.taps.removeListener (&log);
}

TEST_CASE ("A Pattern sets every playing tap, four while none play, in one edit, Random the same for the same seed")
{
    Fixture f;
    auto& lane = f.lane();
    REQUIRE (lane.count() == 0);
    lane.applyPattern (TapPattern::even);
    REQUIRE (lane.count() == 4);
    const auto even = plugkit::tapPattern (TapPattern::even, 4);
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK_THAT (lane.taps()[i].fraction, WithinAbs (even[i].fraction, 1.0e-6));
        CHECK_THAT (lane.taps()[i].level, WithinAbs (even[i].level, 1.0e-6));
    }

    f.taps.set (*f.taps.count, 6.0f);
    lane.applyPattern (TapPattern::ramp);
    CHECK (lane.count() == 6);
    CHECK_THAT (lane.taps()[5].level, WithinAbs (6.0 / 7.0, 1.0e-6));

    lane.applyPattern (TapPattern::random, 7u);
    const auto random = plugkit::tapPattern (TapPattern::random, 6, 7u);
    for (std::size_t i = 0; i < 6; ++i)
    {
        CHECK_THAT (lane.taps()[i].fraction, WithinAbs (random[i].fraction, 1.0e-6));
        CHECK_THAT (lane.taps()[i].pan, WithinAbs (random[i].pan, 1.0e-6));
    }

    // One edit: each parameter's gesture begins before any value changes.
    Gestures log;
    f.taps.addListener (&log);
    lane.applyPattern (TapPattern::even);
    CHECK (log.begun == 1 + 6 * 3);
    CHECK (log.open == 0);
    f.taps.removeListener (&log);

    const auto menu = TapLane::patternMenu();
    CHECK (menu.getNumItems() == 4); // its header and three patterns
}

TEST_CASE ("The Tap Lane's snapshots: three taps at rest, one hovered with its pill, a Random pattern", "[.screens]")
{
    Fixture f;
    f.three();
    auto& lane = f.lane();
    harness::writeSnapshot (render (*f.view), "tap-lane-three-taps");
    lane.mouseMove (harness::mouseEvent (lane, f.at (0.5, 0.5), {}, f.at (0.5, 0.5), 1));
    REQUIRE (lane.litTap() == 1);
    harness::writeSnapshot (render (*f.view), "tap-lane-hovered");
    lane.mouseExit (harness::mouseEvent (lane, {}, {}, {}, 1));
    f.taps.set (*f.taps.count, 7.0f);
    lane.applyPattern (TapPattern::random, 3u);
    harness::writeSnapshot (render (*f.view), "tap-lane-random");
}

TEST_CASE ("The floating + rides the lane's top over empty spots, and a click on it adds a tap there at full level")
{
    Fixture f;
    f.three();
    auto& lane = f.lane();
    const auto move = [&lane] (juce::Point<float> p) { lane.mouseMove (harness::mouseEvent (lane, p)); };

    // Off by default.
    move ({ 400.0f, 6.0f });
    CHECK_FALSE (lane.addButtonCentre().has_value());

    lane.setAddButton (true);
    move ({ 400.0f, 6.0f });
    REQUIRE (lane.addButtonCentre().has_value());
    CHECK_THAT (lane.addButtonCentre()->x, WithinAbs (400.0, 1.0e-4));
    CHECK_THAT (lane.addButtonCentre()->y, WithinAbs (TapLane::addBand / 2.0, 1.0e-4));
    // Below its band, or over a tap, it goes.
    move ({ 400.0f, TapLane::addBand + 20.0f });
    CHECK_FALSE (lane.addButtonCentre().has_value());
    f.taps.set (*f.taps.taps[1].level, 1.0f); // its top in the band
    move ({ lane.topOf (1).x - static_cast<float> (lane.getX()), 6.0f });
    CHECK_FALSE (lane.addButtonCentre().has_value());

    // A click on it: a tap at that fraction, full level, one edit.
    Gestures log;
    f.taps.addListener (&log);
    const juce::Point<float> plus { 0.4f * static_cast<float> (lane.getWidth()), 6.0f };
    move (plus);
    REQUIRE (lane.addButtonCentre().has_value());
    press (lane, plus, {});
    REQUIRE (lane.count() == 4);
    CHECK_THAT (f.taps.plain (*f.taps.taps[3].fraction), WithinAbs (0.4, 1.0e-3));
    CHECK_THAT (f.taps.plain (*f.taps.taps[3].level), WithinAbs (1.0, 1.0e-6));
    CHECK (log.open == 0);
    f.taps.removeListener (&log);

    // It paints in the second colour where it rides (off the new tap, which now stands under the old spot).
    move ({ 0.62f * static_cast<float> (lane.getWidth()), 6.0f });
    REQUIRE (lane.addButtonCentre().has_value());
    const auto image = render (*f.view);
    const auto at = (*lane.addButtonCentre() + lane.getPosition().toFloat()).roundToInt();
    CHECK (teal (image.getPixelAt (at.x, at.y)));

    // Never while maxTaps play, and gone when turned off.
    f.taps.set (*f.taps.count, static_cast<float> (maxTaps));
    CHECK_FALSE (lane.addButtonCentre().has_value());
    f.taps.set (*f.taps.count, 3.0f);
    lane.setAddButton (false);
    CHECK_FALSE (lane.addButtonCentre().has_value());
}
