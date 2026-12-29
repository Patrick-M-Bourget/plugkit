// New in plugkit: the Loudness Meter (LoudnessMeter.h) against a test source standing in for a plugin's processor
// over a loudness::Tap: what it reads, how it draws the reading and the Target, when it repaints, and its restart.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LoudnessMeter.h"
#include "plugkit/ui/LoudnessTargetText.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using plugkit::loudness::Reading;
using plugkit::ui::LoudnessMeter;

namespace
{
namespace colour = staple::tokens::colour;

// A plugin's processor as the Loudness Meter reads it: the reading is what the test plays, the Target what it sets.
class LoudnessProcessor final : public plugkit::test::TestProcessor, public plugkit::ui::LoudnessSource
{
public:
    Reading playing;
    double targetLufs = -std::numeric_limits<double>::infinity();
    int restarts = 0;

    Reading readLoudness() override { return playing; }
    void restartLoudness() override
    {
        ++restarts;
        playing = {};
    }
    double loudnessTargetLufs() const override { return targetLufs; }

    juce::AudioProcessorEditor* createEditor() override;
};

class LoudnessEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit LoudnessEditor (LoudnessProcessor& p) : AudioProcessorEditor (p), tick (p), meter (p)
    {
        addAndMakeVisible (meter);
        setSize (120, 400);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    void resized() override { meter.setBounds (getLocalBounds().withSizeKeepingCentre (30, 360)); }

private:
    plugkit::ui::EditorTick tick;
    LoudnessMeter meter;
};

juce::AudioProcessorEditor* LoudnessProcessor::createEditor() { return new LoudnessEditor (*this); }

using Host = harness::OpenEditor<LoudnessProcessor>;

Reading loud (double shortTerm, double momentary)
{
    Reading r;
    r.shortTerm = shortTerm;
    r.momentary = momentary;
    r.integrated = shortTerm - 1.0;
    r.range = 4.2;
    r.rangeReady = true;
    r.truePeak = std::pow (10.0, -1.0 / 20.0);
    r.seconds = 12.0;
    return r;
}

const juce::String minus = juce::String::charToString (0x2212);

// The meter's own picture at width by height, read after one tick of what processor plays.
juce::Image paintMeter (LoudnessProcessor& processor, int width, int height)
{
    Host host;
    host.processor.playing = processor.playing;
    host.processor.targetLufs = processor.targetLufs;
    auto& meter = host.showing<LoudnessMeter>();
    meter.setSize (width, height);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (meter.shownReading().shortTerm, processor.playing.shortTerm); }));
    return harness::paintImage (width, height, [&] (juce::Graphics& g) { meter.paintEntireComponent (g, false); });
}

// The rows of column x where the image is (near) colour.
std::vector<int> rowsIn (const juce::Image& image, int x, juce::Colour colour)
{
    std::vector<int> rows;
    for (int y = 0; y < image.getHeight(); ++y)
    {
        const auto p = image.getPixelAt (x, y);
        if (std::abs (p.getRed() - colour.getRed()) <= 3 && std::abs (p.getGreen() - colour.getGreen()) <= 3
            && std::abs (p.getBlue() - colour.getBlue()) <= 3 && p.getAlpha() > 200)
            rows.push_back (y);
    }
    return rows;
}

} // namespace

TEST_CASE ("The Loudness Meter's scale runs from -36 LUFS at its bottom to 0 LUFS at its top, silence at the bottom")
{
    CHECK_THAT (LoudnessMeter::position (-36.0), WithinAbs (0.0, 1.0e-12));
    CHECK_THAT (LoudnessMeter::position (0.0), WithinAbs (1.0, 1.0e-12));
    CHECK_THAT (LoudnessMeter::position (-18.0), WithinAbs (0.5, 1.0e-12));
    CHECK_THAT (LoudnessMeter::position (-60.0), WithinAbs (0.0, 1.0e-12));
    CHECK_THAT (LoudnessMeter::position (3.0), WithinAbs (1.0, 1.0e-12));
    CHECK_THAT (LoudnessMeter::position (-std::numeric_limits<double>::infinity()), WithinAbs (0.0, 1.0e-12));
}

TEST_CASE ("The Loudness Meter shows Short-term's number, and lists the whole reading in its tooltip")
{
    CHECK (LoudnessMeter::numberText (-14.24) == minus + "14.2");
    CHECK (LoudnessMeter::numberText (-std::numeric_limits<double>::infinity()) == minus + "inf");
    CHECK (LoudnessMeter::describe (loud (-14.0, -12.0))
           == "Momentary " + minus + "12.0 LUFS, Short-term " + minus + "14.0 LUFS, Integrated " + minus + "15.0 LUFS, Range 4.2 LU, True Peak "
                  + minus + "1.0 dBTP. Click to restart.");
    CHECK (LoudnessMeter::describe ({})
           == "Momentary " + minus + "inf LUFS, Short-term " + minus + "inf LUFS, Integrated " + minus + "inf LUFS, Range pending, True Peak "
                  + minus + "inf dBTP. Click to restart.");
}

TEST_CASE ("The Loudness Meter reads its source on the editor's tick, and its tooltip and screen-reader value follow")
{
    Host host;
    auto& meter = host.showing<LoudnessMeter>();
    host.processor.playing = loud (-14.0, -12.0);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (meter.shownReading().shortTerm, -14.0); }));
    CHECK (meter.getTooltip() == LoudnessMeter::describe (loud (-14.0, -12.0)));
    auto* handler = meter.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::button);
    CHECK (handler->getTitle() == "Loudness Meter");
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == LoudnessMeter::describe (loud (-14.0, -12.0)));
}

TEST_CASE ("The Loudness Meter restarts its source on a click, on Space or Return, and on a screen reader's press")
{
    Host host;
    auto& meter = host.showing<LoudnessMeter>();
    meter.mouseDown (harness::mouseEvent (meter, { 15.0f, 100.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK (host.processor.restarts == 1);
    CHECK (meter.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (meter.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (host.processor.restarts == 3);
    CHECK_FALSE (meter.keyPressed (juce::KeyPress ('a')));
    CHECK (host.processor.restarts == 3);
    auto* handler = meter.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getActions().invoke (juce::AccessibilityActionType::press));
    CHECK (host.processor.restarts == 4);
    CHECK (meter.getWantsKeyboardFocus());
}

TEST_CASE ("The Loudness Meter repaints only while what it draws changes: not on silence, nor on a steady reading")
{
    Host host;
    auto& meter = host.showing<LoudnessMeter>();
    REQUIRE (host.settleUntil ([&] { return host.editorTick().rateHz() == plugkit::ui::EditorTick::idleHz; }));
    auto& repaints = harness::countRepaintsOf (meter);
    host.settle (300);
    CHECK (repaints.count == 0);

    host.processor.playing = loud (-14.0, -12.0);
    REQUIRE (host.settleUntil ([&] { return repaints.count > 0; }));
    // Held there, nothing new to draw, and the tick idles again.
    REQUIRE (host.settleUntil ([&] { return host.editorTick().rateHz() == plugkit::ui::EditorTick::idleHz; }));
    const int steady = repaints.count;
    host.settle (300);
    CHECK (repaints.count == steady);
    // A change below a tenth draws nothing new either.
    host.processor.playing.shortTerm = -14.01;
    host.settle (200);
    CHECK (repaints.count == steady);
    // A new Target does.
    host.processor.targetLufs = -14.0;
    REQUIRE (host.settleUntil ([&] { return repaints.count > steady; }));
}

TEST_CASE ("The Loudness Meter draws Short-term up from its rail's bottom, and the Target as a tick across the rail")
{
    juce::ScopedJuceInitialiser_GUI juce;
    LoudnessProcessor processor;
    processor.playing = loud (-18.0, -18.0);
    processor.targetLufs = -9.0;
    constexpr int width = 30, height = 400;
    const auto image = paintMeter (processor, width, height);

    // The bar: 10 px centred under the number, from 16 px down to the bottom.
    const float top = static_cast<float> (LoudnessMeter::numberHeight) + 2.0f;
    const auto yOf = [&] (double lufs) { return static_cast<float> (height) - static_cast<float> (LoudnessMeter::position (lufs)) * (static_cast<float> (height) - top); };
    // Above Short-term (−18 LUFS, half way) only the track; below it the meters' colours.
    const auto above = image.getPixelAt (width / 2, juce::roundToInt (yOf (-24.0 + 18.0 - 6.0)));
    CHECK (above.getAlpha() < 200);
    const auto below = image.getPixelAt (width / 2, juce::roundToInt (yOf (-27.0)));
    CHECK (below.getAlpha() > 200);
    // The Target's tick, in text1, reaches past the bar on both sides.
    const auto targetRows = rowsIn (image, width / 2 - 6, colour::text1);
    REQUIRE_FALSE (targetRows.empty());
    CHECK (std::abs (static_cast<float> (targetRows.front()) - yOf (-9.0)) <= 1.0f);
    CHECK (rowsIn (image, width / 2 + 6, colour::text1) == targetRows);
    // No Target, no tick.
    processor.targetLufs = -std::numeric_limits<double>::infinity();
    CHECK (rowsIn (paintMeter (processor, width, height), width / 2 - 6, colour::text1).empty());
}

// Renders the meter mid-song against a −14 LUFS Target for checking by hand (harness::writeSnapshot): loudness-meter.
TEST_CASE ("The Loudness Meter's snapshot")
{
    Host host;
    host.processor.playing = loud (-15.3, -12.1);
    host.processor.targetLufs = -14.0;
    auto& meter = host.showing<LoudnessMeter>();
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (meter.shownReading().shortTerm, -15.3); }));
    harness::writeSnapshot (*host.editor, "loudness-meter");
}

TEST_CASE ("Loudness Targets keep their stored order, and read as a level with a short name on the chip and a name with a level in the menu")
{
    using plugkit::loudness::Target;
    using plugkit::loudness::infoOf;
    using plugkit::loudness::targets;
    using plugkit::ui::loudnessTargetLabels;
    using plugkit::ui::loudnessTargetNames;
    using plugkit::ui::loudnessTargetText;

    const auto minus = juce::String::fromUTF8 ("\xe2\x88\x92");

    CHECK (targets.size() == 6);
    for (int i = 0; i < 6; ++i)
    {
        CHECK (targets[i].id == static_cast<Target> (i));
        CHECK (&infoOf (static_cast<Target> (i)) == &targets[i]);
    }

    CHECK (loudnessTargetNames() == juce::StringArray { "Streaming", "Apple Music", "Podcast", "Broadcast", "Loud master", "Off" });

    CHECK (loudnessTargetText (Target::streaming) == minus + "14 (Strm)");
    CHECK (loudnessTargetText (Target::appleMusic) == minus + "16 (Apple)");
    CHECK (loudnessTargetText (Target::podcast) == minus + "16 (Pod)");
    CHECK (loudnessTargetText (Target::broadcast) == minus + "23 (Bcast)");
    CHECK (loudnessTargetText (Target::loudMaster) == minus + "9 (Loud)");
    CHECK (loudnessTargetText (Target::off) == "Off");

    CHECK (loudnessTargetText (Target::streaming, true) == "Streaming " + minus + "14");
    CHECK (loudnessTargetText (Target::appleMusic, true) == "Apple Music " + minus + "16");
    CHECK (loudnessTargetText (Target::podcast, true) == "Podcast " + minus + "16");
    CHECK (loudnessTargetText (Target::broadcast, true) == "Broadcast " + minus + "23");
    CHECK (loudnessTargetText (Target::loudMaster, true) == "Loud master " + minus + "9");
    CHECK (loudnessTargetText (Target::off, true) == "Off");

    const auto labels = loudnessTargetLabels();
    CHECK (labels.text (0) == minus + "14 (Strm)");
    CHECK (labels.item (4) == "Loud master " + minus + "9");
    CHECK (labels.text (5) == "Off");
    CHECK (labels.item (5) == "Off");
}
