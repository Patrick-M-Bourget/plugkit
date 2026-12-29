// New in plugkit: the Peak Meter (PeakMeter.h) against a test source of level records: its scale either way up, what it
// shows and holds, its number, its reset, and where it draws, standing and lying.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/HelpStrip.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/PeakMeter.h"
#include "plugkit/ui/LimiterMeterLayout.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <limits>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;
using plugkit::ui::PeakMeter;

namespace
{
namespace colour = staple::tokens::colour;

struct Record
{
    double leftDb = -100.0, rightDb = -100.0, reductionDb = 0.0;
};

class PeakProcessor final : public plugkit::test::TestProcessor, public LevelHistorySource<Record>
{
public:
    void play (const Record& record, int runs = 1)
    {
        for (int run = 0; run < runs; ++run)
            pending.push_back (record);
    }
    int readLevels (Record* destination, int maxRecords) override
    {
        const auto n = std::min (static_cast<int> (pending.size()), std::max (maxRecords, 0));
        std::copy_n (pending.begin(), n, destination);
        pending.erase (pending.begin(), pending.begin() + n);
        return n;
    }
    void skipLevels() override { pending.clear(); }
    int levelHistoryCapacity() const override { return 512; }
    juce::AudioProcessorEditor* createEditor() override;

private:
    std::vector<Record> pending;
};

PeakMeter::Config standing()
{
    PeakMeter::Config config;
    config.barNames = { "Left", "Right" };
    return config;
}
PeakMeter::Config lying()
{
    return { .orientation = PeakMeter::Orientation::lying, .kind = PeakMeter::Kind::level, .lowDb = -32.0, .highDb = 0.0, .showsNumber = true, .scaleStepDb = 4.0, .barThickness = 6.0f, .barGap = 3.0f, .barNames = { "Left", "Right" }, .numberColour = {} };
}
PeakMeter::Config reduction()
{
    return { .orientation = PeakMeter::Orientation::lying, .kind = PeakMeter::Kind::reduction, .lowDb = -32.0, .highDb = 0.0, .showsNumber = false, .scaleStepDb = 0.0, .barThickness = 6.0f, .barGap = 3.0f, .barNames = {}, .numberColour = {} };
}

class PeakEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit PeakEditor (PeakProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          levels (history, { &Record::leftDb, &Record::rightDb }, "Input", standing()),
          strip (history, { &Record::leftDb, &Record::rightDb }, "Output", lying()),
          removed (history, { &Record::reductionDb }, "Gain Reduction", reduction())
    {
        addAndMakeVisible (levels);
        addAndMakeVisible (strip);
        addAndMakeVisible (removed);
        setSize (600, 400);
    }
    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    void resized() override
    {
        levels.setBounds (10, 10, 40, 300);
        strip.setBounds (100, 10, 400, 30);
        removed.setBounds (100, 50, 400 - static_cast<int> (PeakMeter::lyingNumberWidth) - 4, 8);
    }

    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    PeakMeter levels, strip, removed;
};

juce::AudioProcessorEditor* PeakProcessor::createEditor() { return new PeakEditor (*this); }

using Host = harness::OpenEditor<PeakProcessor>;

PeakEditor& editorOf (Host& host) { return dynamic_cast<PeakEditor&> (*host.editor); }

const juce::String minus = juce::String::charToString (0x2212);
} // namespace

TEST_CASE ("Limiter display and study meter scales share one live ceiling")
{
    namespace meters = plugkit::ui::limiterMeters;
    const auto input = meters::inputConfig();
    CHECK (input.showsNumber);
    CHECK (input.highDb == 12.0);
    CHECK (input.barNames.size() == 2);
    double ceiling = -1;
    for (auto orientation : { PeakMeter::Orientation::standing, PeakMeter::Orientation::lying })
    {
        const bool compact = orientation == PeakMeter::Orientation::lying;
        const auto out = meters::outputConfig (orientation, [&ceiling] { return ceiling; });
        const auto gr = meters::reductionConfig (orientation);
        CHECK (out.showsNumber);
        CHECK (out.barNames == input.barNames);
        CHECK (out.lowDb == (compact ? -32 : -48));
        CHECK (out.scaleStepDb == (compact ? 4 : 6));
        CHECK (gr.kind == PeakMeter::Kind::reduction);
        CHECK (gr.lowDb == (compact ? -32 : -12));
        CHECK (gr.scaleStepDb == (compact ? 0 : 3));
        if (! compact) CHECK (gr.numberColour (13.0) != gr.numberColour (6.0));
        for (double db : { -1.0, -3.0 })
        {
            ceiling = db;
            CHECK (out.numberColour (-2) == PeakMeter::ceilingColour (-2, db));
        }
    }
}

TEST_CASE ("A Peak Meter's scale runs from lowDb to highDb for a level, and from 0 dB to lowDb's depth for a reduction")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    CHECK_THAT (editor.levels.position (-60.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (editor.levels.position (6.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (editor.levels.position (-27.0), WithinAbs (0.5, 1.0e-9));
    CHECK_THAT (editor.strip.position (-16.0), WithinAbs (0.5, 1.0e-9));
    CHECK_THAT (editor.removed.position (0.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (editor.removed.position (8.0), WithinAbs (0.25, 1.0e-9));
    CHECK_THAT (editor.removed.position (40.0), WithinAbs (1.0, 1.0e-9));
}

TEST_CASE ("A Peak Meter shows each bar's level, holds the highest as its number until reset, and resets on a click or Space")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    // Ticks of next to no time, so a bar holds where it rose to however many ticks a wait sees: at real time it falls
    // below the level checked within two ticks, which a slow runner's wait can pass in one.
    host.fixTickSeconds (1.0e-9);
    CHECK (editor.levels.numberText() == minus + "inf");
    host.processor.play ({ .leftDb = -3.0, .rightDb = -9.0, .reductionDb = 4.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.levels.shownDb (0) > -3.5; }));
    CHECK_THAT (editor.levels.shownDb (1), WithinAbs (-9.0, 0.5));
    CHECK_THAT (editor.levels.heldDb(), WithinAbs (-3.0, 1.0e-6));
    CHECK (editor.levels.numberText() == minus + "3.0");
    REQUIRE (host.settleUntil ([&] { return editor.removed.shownDb (0) > 3.5; }));

    // Quiet again, the bars fall and the number stays.
    host.fixTickSeconds (1.0 / 60.0);
    CHECK (host.settleUntil ([&] { return editor.levels.shownDb (0) < -30.0; }));
    CHECK (editor.levels.numberText() == minus + "3.0");

    editor.levels.mouseDown (harness::mouseEvent (editor.levels, { 10.0f, 100.0f }, juce::ModifierKeys::rightButtonModifier));
    CHECK (editor.levels.numberText() == minus + "3.0");
    editor.levels.mouseDown (harness::mouseEvent (editor.levels, { 10.0f, 100.0f }, juce::ModifierKeys::leftButtonModifier));
    CHECK (editor.levels.numberText() == minus + "inf");
    host.processor.play ({ .leftDb = -6.0, .rightDb = -6.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return editor.levels.heldDb() > -6.5; }));
    CHECK (editor.levels.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (editor.levels.numberText() == minus + "inf");
    CHECK_FALSE (editor.levels.keyPressed (juce::KeyPress ('a')));
}

TEST_CASE ("Peak meter help distinguishes levels from reduction and tracks resets")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    host.prepareStationaryHover();
    auto& editor = editorOf (host);
    plugkit::ui::HelpStrip help (editor);
    host.processor.play ({ .leftDb = -3.0, .rightDb = -9.0, .reductionDb = 4.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.levels.heldDb() > -3.5 && editor.removed.heldDb() > 3.5; }));
    help.showHelpOf (&editor.removed);
    CHECK (help.shown().text.contains ("Max 4.0 dB"));
    CHECK_FALSE (help.shown().text.contains ("dBFS"));
    help.showHelpOf (&editor.levels);
    CHECK (help.shown().text.contains ("Peak " + minus + "3.0 dBFS"));
    REQUIRE (host.settleUntil ([&] { return editor.levels.shownDb (0) < -12.0; }));
    CHECK (editor.levels.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    REQUIRE (host.settleUntil ([&] { return ! help.shown().text.contains (minus + "3.0 dBFS"); }));
}

TEST_CASE ("Limiter meter colours follow the ceiling with a half-tenth tolerance")
{
    namespace ink = staple::tokens::colour;
    CHECK (PeakMeter::ceilingColour (-0.96, -1.0) == ink::meter1);
    CHECK (PeakMeter::ceilingColour (-0.9, -1.0) == ink::text1);
    CHECK (PeakMeter::ceilingColour (0.3, -1.0) == ink::meterClip);
}

TEST_CASE ("A Peak Meter reads to a screen reader as a button: its bars' levels and its peak, pressed to reset")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    host.processor.play ({ .leftDb = -3.0, .rightDb = -9.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.levels.heldDb() > -3.5; }));
    auto* handler = editor.levels.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::button);
    CHECK (handler->getTitle() == "Input");
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString().contains ("Peak " + minus + "3.0 dB"));
    REQUIRE (handler->getActions().invoke (juce::AccessibilityActionType::press));
    CHECK (editor.levels.numberText() == minus + "inf");
}

TEST_CASE ("A standing Peak Meter puts its number above its bars; a lying one at their right, its scale above and bars stacked")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    const auto standingBars = editor.levels.barsArea();
    CHECK (editor.levels.numberArea().getBottom() <= standingBars.getY());
    CHECK (editor.levels.barArea (1).getX() > editor.levels.barArea (0).getRight());

    const auto lyingBars = editor.strip.barsArea();
    CHECK (editor.strip.numberArea().getX() >= lyingBars.getRight());
    CHECK (editor.strip.scaleArea().getBottom() <= lyingBars.getY());
    CHECK (editor.strip.barArea (1).getY() > editor.strip.barArea (0).getBottom());
    CHECK (editor.removed.numberArea().isEmpty());
}

TEST_CASE ("A lying reduction meter fills from its right end, in the gain-reduction red")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    // Ticks of next to no time, so the bar holds where it rose to however many ticks a wait sees.
    host.fixTickSeconds (1.0e-9);
    host.processor.play ({ .reductionDb = 16.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.removed.shownDb (0) > 15.5; }));
    const auto image = harness::paintImage (editor.removed.getWidth(), editor.removed.getHeight(),
                                            [&] (juce::Graphics& g) { editor.removed.paintEntireComponent (g, false); });
    const auto bar = editor.removed.barArea (0);
    const int y = juce::roundToInt (bar.getCentreY());
    const auto right = image.getPixelAt (juce::roundToInt (bar.getRight()) - 3, y), left = image.getPixelAt (juce::roundToInt (bar.getX()) + 3, y);
    CHECK (right.getRed() > right.getGreen() + 60);
    CHECK (left.getRed() < 40);
}

TEST_CASE ("The Peak Meter areas exactly: standing bars centred under the number, lying bars under the scale and left of the number")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    CHECK (editor.levels.numberArea() == juce::Rectangle<float> (0, 0, 40, 14));
    CHECK (editor.levels.scaleArea().isEmpty());
    CHECK (editor.levels.barsArea() == juce::Rectangle<float> (12, 16, 15, 284));
    CHECK (editor.levels.barArea (0) == juce::Rectangle<float> (12, 16, 6, 284));
    CHECK (editor.levels.barArea (1) == juce::Rectangle<float> (21, 16, 6, 284));

    CHECK (editor.strip.numberArea() == juce::Rectangle<float> (364, 12, 36, 18));
    CHECK (editor.strip.scaleArea() == juce::Rectangle<float> (0, 0, 360, 12));
    CHECK (editor.strip.barsArea() == juce::Rectangle<float> (0, 14, 360, 15));
    CHECK (editor.strip.barArea (1) == juce::Rectangle<float> (0, 23, 360, 6));

    CHECK (editor.removed.barsArea() == juce::Rectangle<float> (0, 0, 360, 6));
    CHECK (editor.removed.scaleArea().isEmpty());
}

TEST_CASE ("The Peak Meter edges: non-finite levels, a reduction's number and spoken peak, Return resets")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    CHECK (editor.removed.numberText() == "0.0");
    CHECK (editor.levels.getTooltip() == "Input. Click to reset its peak.");

    const auto inf = std::numeric_limits<double>::infinity();
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    CHECK (editor.removed.position (inf) == 1.0);
    CHECK (editor.removed.position (-inf) == 0.0);
    CHECK (editor.removed.position (nan) == 0.0);
    CHECK (editor.levels.position (-inf) == 0.0);
    CHECK (editor.levels.position (nan) == 0.0);

    host.fixTickSeconds (0.0); // no fall, so the reading stays exact
    host.processor.play ({ .reductionDb = 4.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.removed.heldDb() > 3.5; }));
    CHECK (editor.removed.numberText() == "4.0");
    auto* handler = editor.removed.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    auto* value = handler->getValueInterface();
    REQUIRE (value != nullptr);
    CHECK (value->getCurrentValueAsString() == "4.0 dB, Peak 4.0 dB");

    // Straight after, no settle between.
    CHECK (editor.removed.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (editor.removed.numberText() == "0.0");
    CHECK_THAT (editor.removed.tickDb (0), WithinAbs (0.0, 1.0e-12));
}

TEST_CASE ("A level Peak Meter takes a scale from the standard list; a reduction meter keeps its own")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    const auto scales = PeakMeter::standardScales();
    REQUIRE (scales.size() == 5);
    CHECK (PeakMeter::scaleNames (scales) == juce::StringArray { "-48 dB", "-32 dB", "-16 dB", "K-14", "Loudness" });
    CHECK (scales[4].loudness);
    CHECK_FALSE (scales[0].loudness);
    editor.strip.setScale (scales[2]);
    CHECK (editor.strip.config().lowDb == -16.0);
    CHECK (editor.strip.config().scaleStepDb == 2.0);
    CHECK_THAT (editor.strip.position (-8.0), WithinAbs (0.5, 1.0e-9));
    editor.strip.setScale (scales[3]);
    CHECK (editor.strip.config().labelOffsetDb == 14.0);
    CHECK_THAT (editor.strip.position (-19.0), WithinAbs (0.5, 1.0e-9));
    // A reduction meter ignores it.
    editor.removed.setScale (scales[2]);
    CHECK (editor.removed.config().lowDb == -32.0);
    // A scale that runs backwards is refused.
    editor.strip.setScale ({ "bad", 0.0, -10.0, 2.0 });
    CHECK (editor.strip.config().lowDb == -38.0);
}

// Renders the lying meters at each standard scale (meter-scales), one under another, at 2x.
TEST_CASE ("Peak Meter scale snapshot: a lying pair at each standard scale", "[.screens]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    host.processor.play ({ .leftDb = -9.0, .rightDb = -11.0, .reductionDb = 2.0 }, 40);
    host.settle (300);
    const auto scales = PeakMeter::standardScales();
    const int rowHeight = editor.strip.getHeight() + 8;
    const auto image = harness::paintImage (2 * (editor.strip.getWidth() + 20), 2 * (rowHeight * 4 + 10), [&] (juce::Graphics& g) {
        g.fillAll (colour::bg0);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        for (int i = 0; i < 4; ++i)
        {
            editor.strip.setScale (scales[static_cast<size_t> (i)]);
            juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation (10.0f, 5.0f + static_cast<float> (i * rowHeight)));
            editor.strip.paint (g);
        }
    });
    harness::writeSnapshot (image, "meter-scales");
}


TEST_CASE ("A mono peak meter ignores the inactive channel and restores both on stereo recall")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    auto config = plugkit::ui::limiterMeters::outputConfig (PeakMeter::Orientation::standing, [] { return -1.0; },
                                                            [] (int channel) { return channel == 0 ? -18.0 : -2.0; });
    PeakMeter meter ("Output", config);
    editor.addAndMakeVisible (meter);
    REQUIRE (host.settleUntil ([&] { return meter.heldDb() == -2; }));
    meter.setMono (true);
    CHECK (meter.bars() == 1);
    REQUIRE (host.settleUntil ([&] { return meter.heldDb() == -18; }));
    REQUIRE (meter.getAccessibilityHandler() != nullptr);
    REQUIRE (meter.getAccessibilityHandler()->getValueInterface() != nullptr);
    CHECK_FALSE (meter.getAccessibilityHandler()->getValueInterface()->getCurrentValueAsString().contains ("Right"));
    meter.setMono (false);
    CHECK (meter.bars() == 2);
    REQUIRE (host.settleUntil ([&] { return meter.heldDb() == -2; }));
}

TEST_CASE ("Full and Compact output meters share a reset and discard holds from the prior peak mode")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    bool tp = true;
    double level = -1.25;
    auto config = plugkit::ui::limiterMeters::outputConfig (PeakMeter::Orientation::standing, [] { return -1.0; },
                                                            [&] (int) { return level; }, [&] { return tp; });
    PeakMeter full ("Full", config);
    config.orientation = PeakMeter::Orientation::lying;
    PeakMeter compact ("Compact", config);
    full.shareResetWith (compact);
    editor.addAndMakeVisible (full);
    editor.addChildComponent (compact);
    REQUIRE (host.settleUntil ([&] { return full.heldDb() > -2 && compact.heldDb() > -2; }));
    CHECK (full.unit() == "dBTP");
    plugkit::ui::HelpStrip help (editor);
    help.showHelpOf (&full);
    CHECK (help.shown().text.endsWith ("dBTP"));
    level = -25;
    full.reset();
    REQUIRE (host.settleUntil ([&] { return full.heldDb() == -25 && compact.heldDb() == -25; }));
    tp = false;
    level = -30;
    REQUIRE (host.settleUntil ([&] { return compact.heldDb() == -30 && full.heldDb() == -30; }));
    CHECK (full.unit() == "dBFS");
    CHECK (compact.unit() == "dBFS");
}

TEST_CASE ("Resetting peak history cannot relatch the old bar while it is decaying")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& levels = editorOf (host).levels;
    host.processor.play ({ .leftDb = -1.0, .rightDb = -2.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return levels.heldDb() > -1.1; }));
    levels.reset();
    host.processor.play ({ .leftDb = -35.0, .rightDb = -38.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return levels.heldDb() > -36; }));
    CHECK_THAT (levels.heldDb(), WithinAbs (-35, 1.0e-6));
}

TEST_CASE ("Peak Meter zoom preserves the actual held level even below the visible bars")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& meter = editorOf (host).strip;
    const auto scales = PeakMeter::standardScales();
    meter.setScale (scales[2]);
    meter.reset();
    host.processor.play ({ .leftDb = -45.0, .rightDb = -39.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return meter.heldDb() > -45; }));
    CHECK (meter.numberText() == minus + "39.0");
    CHECK (meter.position (meter.heldDb()) == 0.0);
    meter.setScale (scales[0]);
    CHECK (meter.position (meter.heldDb()) > 0.0);
    CHECK (meter.numberText() == minus + "39.0");
    meter.setScale (scales[2]);
    meter.reset();
    meter.setScale (scales[0]);
    CHECK (meter.numberText() == minus + "inf");
    CHECK (meter.position (meter.tickDb (0)) == 0.0);
}

TEST_CASE ("Peak Meter standard scales exactly, equal ends refused, and a reduction meter keeping its whole config")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    const auto scales = PeakMeter::standardScales();
    REQUIRE (scales.size() == 5);
    const double expectedLowDb[] = { -48.0, -32.0, -16.0, -38.0, -48.0 };
    const double expectedHighDb[] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
    const double expectedStepDb[] = { 6.0, 4.0, 2.0, 6.0, 6.0 };
    const double expectedOffsetDb[] = { 0.0, 0.0, 0.0, 14.0, 0.0 };
    const bool expectedLoudness[] = { false, false, false, false, true };
    for (int i = 0; i < 5; ++i)
    {
        editor.strip.setScale (scales[static_cast<std::size_t> (i)]);
        const auto& config = editor.strip.config();
        CHECK (config.lowDb == expectedLowDb[i]);
        CHECK (config.highDb == expectedHighDb[i]);
        CHECK (config.scaleStepDb == expectedStepDb[i]);
        CHECK (config.labelOffsetDb == expectedOffsetDb[i]);
        CHECK (scales[static_cast<std::size_t> (i)].loudness == expectedLoudness[i]);
        if (i == 1)
            CHECK_THAT (editor.strip.position (-8.0), WithinAbs (0.75, 1.0e-9));
        if (i == 4)
            CHECK_THAT (editor.strip.position (-24.0), WithinAbs (0.5, 1.0e-9));
    }
    editor.strip.setScale (scales[2]);
    CHECK (editor.strip.config().labelOffsetDb == 0.0);
    // A scale with equal ends is refused: the meter keeps its -16 dB scale.
    editor.strip.setScale ({ "flat", -10.0, -10.0, 2.0 });
    CHECK (editor.strip.config().lowDb == -16.0);
    CHECK (editor.strip.config().highDb == 0.0);
    CHECK (editor.strip.config().scaleStepDb == 2.0);
    // A reduction meter keeps its whole config.
    editor.removed.setScale (scales[3]);
    CHECK (editor.removed.config().lowDb == -32.0);
    CHECK (editor.removed.config().highDb == 0.0);
    CHECK (editor.removed.config().scaleStepDb == 0.0);
    CHECK (editor.removed.config().labelOffsetDb == 0.0);
}

TEST_CASE ("Peak Meter after a new scale keeps its held peak, and a reset clears both channels to the signal floor")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    host.processor.play ({ .leftDb = -10.0, .rightDb = -12.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return editor.strip.heldDb() > -10.5; }));
    CHECK (editor.strip.numberText() == minus + "10.0");
    editor.strip.setScale (PeakMeter::standardScales()[2]);
    CHECK_THAT (editor.strip.heldDb(), WithinAbs (-10.0, 0.05));
    CHECK (editor.strip.numberText() == minus + "10.0");
    // Straight after, no settle between.
    editor.strip.reset();
    CHECK_THAT (editor.strip.heldDb(), WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK_THAT (editor.strip.tickDb (0), WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK_THAT (editor.strip.tickDb (1), WithinAbs (plugkit::levelFloorDb, 1.0e-12));
    CHECK (editor.strip.numberText() == minus + "inf");
}
