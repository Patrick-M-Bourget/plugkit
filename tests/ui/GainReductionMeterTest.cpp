// New in plugkit: the editor's level history (LevelHistory, ShownLevel), the Gain Reduction meter and the meter label,
// lifted from comp1's plugin/ (comp1 at 754016a), with comp1's cases from tests/plugin/LevelHistoryTest.cpp,
// MeterLabelTest.cpp and EditorMetersTest.cpp against a test source, LevelProcessor, in place of comp1's Engine: what
// each case plays is a record per 16-sample run, as comp1's Engine writes them. The cases on what comp1's Engine
// measures (a Transfer Curve's or the Gate's Gain Reduction on a steady level) stay in comp1.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/GainReductionMeter.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/MeterLabel.h"
#include "plugkit/ui/MeterNumber.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using Catch::Matchers::WithinAbs;
using plugkit::ui::GainReductionMeter;
using plugkit::ui::LevelHistory;
using plugkit::ui::LevelHistorySource;
using plugkit::ui::MeterLabel;
using plugkit::ui::ShownLevel;

namespace
{

// A plugin's level record: two stages' Gain Reductions and a level, in dB.
struct Record
{
    double gainReductionDb = 0.0;
    double gateGainReductionDb = 0.0;
    double inputDb = -100.0;
};

// A plugin's processor as the level history reads it: what a test plays waits until it is read, as in an Engine's
// TapRing, up to capacity records, the rest dropped; and its editor is two Gain Reduction meters, the compressor's and
// the Gate's, on the editor's tick and one level history.
class LevelProcessor final : public plugkit::test::TestProcessor, public LevelHistorySource<Record>
{
public:
    static constexpr int capacity = 512;

    void play (const Record& record, int runs = 1)
    {
        for (int run = 0; run < runs && static_cast<int> (pending.size()) < capacity; ++run)
            pending.push_back (record);
    }
    int reads = 0, skips = 0;

    int readLevels (Record* destination, int maxRecords) override
    {
        ++reads;
        const auto n = std::min (static_cast<int> (pending.size()), std::max (maxRecords, 0));
        std::copy_n (pending.begin(), n, destination);
        pending.erase (pending.begin(), pending.begin() + n);
        return n;
    }
    void skipLevels() override
    {
        ++skips;
        pending.clear();
    }
    int levelHistoryCapacity() const override { return capacity; }

    juce::AudioProcessorEditor* createEditor() override;

private:
    std::vector<Record> pending;
};

class LevelEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit LevelEditor (LevelProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          history (*this, p),
          compressor (history, &Record::gainReductionDb, "Gain Reduction"),
          gate (history, &Record::gateGainReductionDb, "Gate Gain Reduction"),
          wideGate (history, &Record::gateGainReductionDb, "Gate Gain Reduction (48 dB scale)", 48.0),
          deepGate (history, &Record::gateGainReductionDb, "Gate Gain Reduction (90 dB scale)", 90.0)
    {
        addAndMakeVisible (compressor);
        addAndMakeVisible (gate);
        addAndMakeVisible (wideGate);
        addAndMakeVisible (deepGate);
        setSize (200, 400);
    }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    LevelHistory<Record>& levelHistory() { return history; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override
    {
        auto area = getLocalBounds();
        compressor.setBounds (area.removeFromLeft (40));
        gate.setBounds (area.removeFromLeft (40));
        wideGate.setBounds (area.removeFromLeft (40));
        deepGate.setBounds (area.removeFromLeft (40));
    }

private:
    plugkit::ui::EditorTick tick;
    LevelHistory<Record> history;
    GainReductionMeter compressor, gate, wideGate, deepGate; // the Gate's on its default, 48 dB and 90 dB scales
};

juce::AudioProcessorEditor* LevelProcessor::createEditor() { return new LevelEditor (*this); }

using Host = harness::OpenEditor<LevelProcessor>;

// A subscriber that keeps every record handed to it.
struct Recorder final : LevelHistory<Record>::Subscriber
{
    std::vector<Record> records;
    void levelsRead (std::span<const Record> read) override { records.insert (records.end(), read.begin(), read.end()); }
};

LevelEditor& editorOf (Host& host) { return dynamic_cast<LevelEditor&> (*host.editor); }

} // namespace

TEST_CASE ("The editor's level history hands every record played after it opened to every subscriber, in order")
{
    Host host;
    CHECK (host.processor.skips == 1);
    // Played while no editor is open: old by the time one opens, which drops it.
    host.editor.reset();
    host.processor.play ({ .inputDb = 9.0 }, 64);
    host.editor.reset (host.processor.createEditor());
    host.editor->addToDesktop (0);
    host.editor->setVisible (true);
    CHECK (host.processor.skips == 2);
    auto& history = editorOf (host).levelHistory();
    Recorder first, second;
    history.subscribe (first);
    history.subscribe (second);
    history.subscribe (first); // twice is once
    constexpr int runs = 200;
    for (int k = 0; k < runs; ++k)
        host.processor.play ({ .inputDb = -static_cast<double> (k) });

    REQUIRE (host.settleUntil ([&] { return first.records.size() >= runs && second.records.size() >= runs; }));
    host.settle (200);
    REQUIRE (first.records.size() == static_cast<size_t> (runs));
    REQUIRE (second.records.size() == static_cast<size_t> (runs));
    for (int k = 0; k < runs; ++k)
    {
        CAPTURE (k);
        CHECK_THAT (first.records[static_cast<size_t> (k)].inputDb, WithinAbs (-k, 0.0));
        CHECK_THAT (second.records[static_cast<size_t> (k)].inputDb, WithinAbs (-k, 0.0));
    }

    // Unsubscribed, it is handed nothing more.
    history.unsubscribe (second);
    host.processor.play ({ .inputDb = 1.0 }, 10);
    REQUIRE (host.settleUntil ([&] { return first.records.size() == static_cast<size_t> (runs + 10); }));
    CHECK (second.records.size() == static_cast<size_t> (runs));
    history.unsubscribe (first);
}

// Notes the rate the editor's tick runs at, at every tick: a tick at activeHz lasts one interval, which a test that
// looks between its own waits can miss.
struct RateProbe final : plugkit::ui::EditorTick::Client
{
    RateProbe (juce::Component& component, const plugkit::ui::EditorTick& t) : Client (component), editorTick (t) {}
    void tick (double) override { rates.push_back (editorTick.rateHz()); }
    bool saw (int hz, std::size_t from) const { return std::find (rates.begin() + static_cast<std::ptrdiff_t> (from), rates.end(), hz) != rates.end(); }
    const plugkit::ui::EditorTick& editorTick;
    std::vector<int> rates;
};

TEST_CASE ("The level history keeps the editor's tick at its active rate while records arrive, and lets it idle after")
{
    Host host;
    juce::Component probed;
    RateProbe probe (probed, host.editorTick());
    host.editor->addAndMakeVisible (probed);
    REQUIRE (host.settleUntil ([&] { return host.editorTick().rateHz() == plugkit::ui::EditorTick::idleHz; }));
    const std::size_t before = probe.rates.size();
    host.processor.play ({ .inputDb = -6.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return probe.saw (plugkit::ui::EditorTick::activeHz, before); }));
    const auto active = static_cast<std::size_t> (
        std::find (probe.rates.begin() + static_cast<std::ptrdiff_t> (before), probe.rates.end(), plugkit::ui::EditorTick::activeHz) - probe.rates.begin());
    CHECK (host.settleUntil ([&] { return probe.saw (plugkit::ui::EditorTick::idleHz, active); }));
    host.editor->removeChildComponent (&probed);
}

TEST_CASE ("A shown level shows the loudest read since the last tick, rises at once, falls at 20 dB/s, and stays within its floor and ceiling")
{
    juce::ScopedJuceInitialiser_GUI juce;
    LevelProcessor processor;
    juce::Component editor;
    LevelHistory<Record> history (editor, processor);
    ShownLevel<Record> shown (history, &Record::gainReductionDb, 0.0, 24.0);
    const auto read = [&] (std::vector<double> levels) {
        for (auto db : levels)
            processor.play ({ .gainReductionDb = db });
        history.tick (0.0);
    };

    read ({ 3.0, 12.0, 6.0 });
    CHECK_THAT (shown.next (0.0), WithinAbs (12.0, 1.0e-12));
    // Nothing louder since: it falls 20 dB/s, 2 dB in 0.1 s, no lower than what it read.
    read ({ 1.0 });
    CHECK_THAT (shown.next (0.1), WithinAbs (10.0, 1.0e-12));
    read ({ 9.5 });
    CHECK_THAT (shown.next (0.1), WithinAbs (9.5, 1.0e-12));
    // Nothing read: from the floor, so it goes on falling to it.
    CHECK_THAT (shown.next (0.25), WithinAbs (4.5, 1.0e-12));
    CHECK_THAT (shown.next (1.0), WithinAbs (0.0, 1.0e-12));
    // Over the ceiling it shows the ceiling, and below the floor the floor.
    read ({ 40.0 });
    CHECK_THAT (shown.next (0.0), WithinAbs (24.0, 1.0e-12));
    read ({ -5.0 });
    CHECK_THAT (shown.next (10.0), WithinAbs (0.0, 1.0e-12));
}

TEST_CASE ("A shown level unsubscribes as it goes, and a subscriber may unsubscribe while it is handed records")
{
    juce::ScopedJuceInitialiser_GUI juce;
    LevelProcessor processor;
    juce::Component editor;
    LevelHistory<Record> history (editor, processor);
    {
        ShownLevel<Record> gone (history, &Record::gainReductionDb, 0.0);
    }
    struct Leaving final : LevelHistory<Record>::Subscriber
    {
        LevelHistory<Record>* from = nullptr;
        int handed = 0;
        void levelsRead (std::span<const Record>) override
        {
            ++handed;
            from->unsubscribe (*this);
        }
    } leaving;
    leaving.from = &history;
    Recorder after;
    history.subscribe (leaving);
    history.subscribe (after);
    processor.play ({}, 3);
    history.tick (0.0);
    processor.play ({}, 3);
    history.tick (0.0);
    CHECK (leaving.handed == 1);
    CHECK (after.records.size() == 6);
}

namespace
{

// A level history source whose capacity a test sets, one record per push.
struct SizedSource final : LevelHistorySource<Record>
{
    int capacity = 512;
    std::vector<Record> pending;
    std::vector<int> asked; // every maxRecords the source was asked for

    int readLevels (Record* destination, int maxRecords) override
    {
        asked.push_back (maxRecords);
        const auto n = std::min (static_cast<int> (pending.size()), std::max (maxRecords, 0));
        std::copy_n (pending.begin(), n, destination);
        pending.erase (pending.begin(), pending.begin() + n);
        return n;
    }
    void skipLevels() override { pending.clear(); }
    int levelHistoryCapacity() const override { return capacity; }
};

} // namespace

TEST_CASE ("The level history reads at most its capacity each tick, at least one record, and hands out nothing when nothing was read")
{
    juce::ScopedJuceInitialiser_GUI juce;
    SizedSource source;
    juce::Component editor;
    LevelHistory<Record> history (editor, source);

    std::vector<std::size_t> sizes;
    std::vector<double> inputDb;
    struct Sizing final : LevelHistory<Record>::Subscriber
    {
        std::vector<std::size_t>* sizes = nullptr;
        std::vector<double>* inputDb = nullptr;
        void levelsRead (std::span<const Record> records) override
        {
            sizes->push_back (records.size());
            for (const auto& record : records)
                inputDb->push_back (record.inputDb);
        }
    } sizing;
    sizing.sizes = &sizes;
    sizing.inputDb = &inputDb;
    history.subscribe (sizing);

    CHECK (history.isActive() == false);

    source.capacity = 2;
    for (int k = 0; k < 5; ++k)
        source.pending.push_back ({ .inputDb = -static_cast<double> (k) });
    history.tick (0.0);
    CHECK (source.asked.back() == 2);
    CHECK (sizes == std::vector<std::size_t> { 2 });
    CHECK (history.isActive());
    history.tick (0.0);
    history.tick (0.0);
    CHECK (sizes == std::vector<std::size_t> { 2, 2, 1 });
    CHECK (inputDb == std::vector<double> { 0.0, -1.0, -2.0, -3.0, -4.0 });
    history.tick (0.0);
    CHECK (sizes == std::vector<std::size_t> { 2, 2, 1 });
    CHECK (history.isActive() == false);

    source.capacity = 0;
    source.pending.push_back ({ .inputDb = 0.0 });
    source.pending.push_back ({ .inputDb = -1.0 });
    history.tick (0.0);
    CHECK (source.asked.back() == 1);
    CHECK (sizes.back() == 1);
    CHECK (history.isActive());
    source.capacity = -3;
    history.tick (0.0);
    CHECK (source.asked.back() == 1);
    CHECK (sizes.back() == 1);

    source.capacity = 3;
    for (int k = 0; k < 4; ++k)
        source.pending.push_back ({ .inputDb = -static_cast<double> (k) });
    history.tick (0.0);
    CHECK (source.asked.back() == 3);
    CHECK (sizes.back() == 3);
    history.tick (0.0);
    CHECK (sizes.back() == 1);
}

TEST_CASE ("A shown level with no ceiling shows any level above its floor")
{
    juce::ScopedJuceInitialiser_GUI juce;
    SizedSource source;
    juce::Component editor;
    LevelHistory<Record> history (editor, source);
    ShownLevel<Record> shown (history, &Record::gainReductionDb, -60.0);

    CHECK (shown.next (0.3) == -60.0);

    source.pending.push_back ({ .gainReductionDb = 40.0 });
    source.pending.push_back ({ .gainReductionDb = 100.0 });
    history.tick (0.0);
    CHECK (shown.next (0.0) == 100.0);
    CHECK (shown.next (0.5) == 90.0);

    source.pending.push_back ({ .gainReductionDb = -80.0 });
    history.tick (0.0);
    CHECK (shown.next (10.0) == -60.0);
}

TEST_CASE ("The Gain Reduction meter reads 0 with no Gain Reduction, and repaints only while it moves")
{
    Host host;
    host.fixTickSeconds (1.0 / 60.0);
    auto& meter = host.showing<GainReductionMeter> ("Gain Reduction");
    REQUIRE (host.settleUntil ([&] { return host.editorTick().rateHz() == plugkit::ui::EditorTick::idleHz; }));
    auto& repaints = harness::countRepaintsOf (meter);
    host.processor.play ({}, 64);
    host.settle (300);
    CHECK (meter.shownDb() == 0.0);
    CHECK (repaints.count == 0);

    host.processor.play ({ .gainReductionDb = 6.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return meter.shownDb() > 0.0; }));
    CHECK (repaints.count > 0);
    meter.setCachedComponentImage (nullptr);
}

TEST_CASE ("The Gain Reduction meter reads its own stage's Gain Reduction, and falls at 20 dB/s when it stops")
{
    Host host;
    // Ticks all but no time long while it rises, so a tick that lands before the look doesn't move it.
    host.fixTickSeconds (1.0e-9);
    auto& compressor = host.showing<GainReductionMeter> ("Gain Reduction");
    auto& gate = host.showing<GainReductionMeter> ("Gate Gain Reduction");
    host.processor.play ({ .gainReductionDb = 7.5, .gateGainReductionDb = 0.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return compressor.shownDb() > 0.0; }));
    CHECK_THAT (compressor.shownDb(), WithinAbs (7.5, 1.0e-6));
    CHECK (gate.shownDb() == 0.0);

    // Nothing more: each tick falls 20 dB/s * 1/60 s.
    host.fixTickSeconds (1.0 / 60.0);
    const double before = compressor.shownDb();
    const int ticks = host.editorTick().count();
    REQUIRE (host.settleUntil ([&] { return host.editorTick().count() >= ticks + 6; }));
    const int fell = host.editorTick().count() - ticks;
    CHECK_THAT (compressor.shownDb(), WithinAbs (std::max (0.0, before - 20.0 * fell / 60.0), 1.0e-9));
    REQUIRE (host.settleUntil ([&] { return compressor.shownDb() == 0.0; }));
}

TEST_CASE ("A Gain Reduction over the meter's scale fills the bar, and a screen reader reads the true dB")
{
    Host host;
    host.fixTickSeconds (0.0); // no fall, so a tick before the look leaves it where it read
    auto& meter = host.showing<GainReductionMeter> ("Gain Reduction");
    CHECK (meter.getName() == "Gain Reduction");
    CHECK (meter.getTooltip() == "Gain Reduction");
    CHECK_FALSE (meter.getWantsKeyboardFocus());
    host.processor.play ({ .gainReductionDb = 30.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return meter.shownDb() > 0.0; }));
    CHECK (meter.shownDb() == 30.0);
    CHECK (meter.position (meter.shownDb()) == 1.0);
    auto* handler = meter.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::progressBar);
    CHECK (handler->getTitle() == "Gain Reduction");
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->isReadOnly());
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "30.0 dB");
}

TEST_CASE ("The Gain Reduction meter's scale runs linearly from 0 dB at the top to 24 dB at the bottom, unless the plugin sets another")
{
    Host host;
    const auto& meter = host.showing<GainReductionMeter> ("Gain Reduction");
    CHECK (meter.scaleDb() == GainReductionMeter::defaultScaleDb);
    CHECK (meter.scaleDb() == 24.0);
    CHECK (meter.labelStepDb() == 6.0);
    CHECK (meter.position (0.0) == 0.0);
    CHECK (meter.position (-3.0) == 0.0);
    CHECK_THAT (meter.position (6.0), WithinAbs (0.25, 1.0e-12));
    CHECK (meter.position (24.0) == 1.0);
    CHECK (meter.position (48.0) == 1.0);

    const auto& deep = host.showing<GainReductionMeter> ("Gate Gain Reduction (90 dB scale)");
    CHECK (deep.scaleDb() == 90.0);
    CHECK (deep.labelStepDb() == 18.0);
    CHECK_THAT (deep.position (45.0), WithinAbs (0.5, 1.0e-12));
    CHECK_THAT (deep.position (24.0), WithinAbs (24.0 / 90.0, 1.0e-12));
    CHECK (deep.position (90.0) == 1.0);
    CHECK (deep.position (120.0) == 1.0);
}

TEST_CASE ("The Gain Reduction meter's labels are spaced to suit its scale, five steps at most")
{
    CHECK (GainReductionMeter::labelStepFor (5.0) == 1.0);
    CHECK (GainReductionMeter::labelStepFor (12.0) == 3.0);
    CHECK (GainReductionMeter::labelStepFor (15.0) == 3.0);
    CHECK (GainReductionMeter::labelStepFor (24.0) == 6.0);
    CHECK (GainReductionMeter::labelStepFor (48.0) == 12.0);
    CHECK (GainReductionMeter::labelStepFor (60.0) == 12.0);
    CHECK (GainReductionMeter::labelStepFor (72.0) == 18.0);
    CHECK (GainReductionMeter::labelStepFor (90.0) == 18.0);
    CHECK (GainReductionMeter::labelStepFor (120.0) == 24.0);
    CHECK (GainReductionMeter::labelStepFor (150.0) == 30.0);
    CHECK (GainReductionMeter::labelStepFor (200.0) == 60.0);
    for (double scale = 1.0; scale <= 300.0; scale += 1.0)
    {
        CAPTURE (scale);
        CHECK (scale / GainReductionMeter::labelStepFor (scale) <= 5.0);
    }
}

TEST_CASE ("On a 90 dB scale the bar follows a deep Gain Reduction, its labels run 0 to 90, and a screen reader reads the same value")
{
    Host host;
    host.fixTickSeconds (0.0); // no fall, so the bar stays where it read
    auto& meter = host.showing<GainReductionMeter> ("Gate Gain Reduction (90 dB scale)");
    auto& narrow = host.showing<GainReductionMeter> ("Gate Gain Reduction");
    const auto paint = [&] {
        return harness::paintImage (meter.getWidth(), meter.getHeight(), [&] (juce::Graphics& g) { meter.paintEntireComponent (g, false); });
    };
    const int x = 30, top = GainReductionMeter::labelHeight / 2, length = meter.getHeight() - GainReductionMeter::labelHeight;
    const auto yOf = [&] (double db) { return top + juce::roundToInt (length * meter.position (db)); };
    const auto near = [] (juce::Colour a, juce::Colour b) {
        return std::abs (a.getRed() - b.getRed()) <= 4 && std::abs (a.getGreen() - b.getGreen()) <= 4 && std::abs (a.getBlue() - b.getBlue()) <= 4;
    };
    host.processor.play ({ .gateGainReductionDb = 60.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return meter.shownDb() == 60.0; }));
    const auto reading = paint();
    // The bar reaches two thirds down: filled at 55 dB, the track at 65 dB. The 24 dB meter beside it is full.
    CHECK_FALSE (near (reading.getPixelAt (x, yOf (55.0)), staple::tokens::colour::meterTrack));
    CHECK (near (reading.getPixelAt (x, yOf (65.0)), staple::tokens::colour::meterTrack));
    CHECK (narrow.position (narrow.shownDb()) == 1.0);
    // Labels at 0, 18, 36, 54, 72 and 90 dB: text to the bar's left at each, none between.
    const auto inkAt = [&] (double db) {
        for (int dx = 2; dx < 18; ++dx)
            for (int dy = -2; dy <= 2; ++dy)
                if (! near (reading.getPixelAt (dx, yOf (db) + dy), staple::tokens::colour::bg0) && reading.getPixelAt (dx, yOf (db) + dy).getAlpha() > 0)
                    return true;
        return false;
    };
    for (double db : { 0.0, 18.0, 36.0, 54.0, 72.0, 90.0 })
    {
        CAPTURE (db);
        CHECK (inkAt (db));
    }
    for (double db : { 9.0, 27.0, 45.0, 63.0, 81.0 })
    {
        CAPTURE (db);
        CHECK_FALSE (inkAt (db));
    }
    auto* handler = meter.getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == "60.0 dB");
    CHECK (narrow.getAccessibilityHandler()->getValueInterface()->getCurrentValueAsString() == "60.0 dB");
}

TEST_CASE ("The Gain Reduction meter's rail is the design system's meter track, and its bar hangs from the top in the dynamics range gradient")
{
    Host host;
    host.fixTickSeconds (0.0); // no fall, so the bar stays where it read
    auto& meter = host.showing<GainReductionMeter> ("Gain Reduction");
    const auto near = [] (juce::Colour a, juce::Colour b) {
        return std::abs (a.getRed() - b.getRed()) <= 4 && std::abs (a.getGreen() - b.getGreen()) <= 4 && std::abs (a.getBlue() - b.getBlue()) <= 4
               && std::abs (a.getAlpha() - b.getAlpha()) <= 4;
    };
    const auto paint = [&] {
        return harness::paintImage (meter.getWidth(), meter.getHeight(), [&] (juce::Graphics& g) { meter.paintEntireComponent (g, false); });
    };
    // The bar: the right half of the 40 px meter, inset 3 px each side, from 6 px down to 6 px above the bottom.
    const int x = 30, top = GainReductionMeter::labelHeight / 2, length = meter.getHeight() - GainReductionMeter::labelHeight;
    const auto yOf = [&] (double db) { return top + juce::roundToInt (length * meter.position (db)); };
    const auto silent = paint();
    CHECK (near (silent.getPixelAt (x, yOf (3.0)), staple::tokens::colour::meterTrack));
    CHECK (near (silent.getPixelAt (x, yOf (18.0)), staple::tokens::colour::meterTrack));

    host.processor.play ({ .gainReductionDb = 12.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return meter.shownDb() == 12.0; }));
    const auto reading = paint();
    // Above 12 dB the bar, from dynRange at its top toward dynRangeInner; below it the track.
    const auto bar = juce::ColourGradient::vertical (staple::tokens::colour::dynRange,
                                                     static_cast<float> (top),
                                                     staple::tokens::colour::dynRangeInner,
                                                     static_cast<float> (top + length));
    for (double db : { 1.0, 6.0, 11.0 })
    {
        CAPTURE (db);
        CHECK (near (reading.getPixelAt (x, yOf (db)), bar.getColourAtPosition ((yOf (db) + 0.5 - top) / length)));
    }
    CHECK (near (reading.getPixelAt (x, yOf (13.0)), staple::tokens::colour::meterTrack));
    // The left half holds the scale's labels, not the bar.
    CHECK_FALSE (near (reading.getPixelAt (10, yOf (1.0)), bar.getColourAtPosition (0.0)));
}

TEST_CASE ("With the number above, the Gain Reduction meter reads as a number over a centred bar, with no scale")
{
    Host host;
    host.fixTickSeconds (0.0); // no fall, so the bar stays where it read
    auto& meter = host.showing<GainReductionMeter> ("Gain Reduction");
    CHECK_FALSE (meter.showsNumberAbove());
    meter.showNumberAbove (true);
    CHECK (meter.showsNumberAbove());
    CHECK (meter.numberText() == "0.0");
    const auto near = [] (juce::Colour a, juce::Colour b) {
        return std::abs (a.getRed() - b.getRed()) <= 4 && std::abs (a.getGreen() - b.getGreen()) <= 4 && std::abs (a.getBlue() - b.getBlue()) <= 4;
    };
    const auto paint = [&] {
        return harness::paintImage (meter.getWidth(), meter.getHeight(), [&] (juce::Graphics& g) { meter.paintEntireComponent (g, false); });
    };

    host.processor.play ({ .gainReductionDb = 12.0 }, 4);
    REQUIRE (host.settleUntil ([&] { return meter.shownDb() == 12.0; }));
    CHECK (meter.numberText() == "12.0");
    const auto reading = paint();
    // The bar: 10 px, centred in the 40 px meter, from under the number to the bottom.
    const int top = plugkit::ui::meterNumberHeight + plugkit::ui::meterNumberGap, length = meter.getHeight() - top;
    const auto yOf = [&] (double db) { return top + juce::roundToInt (length * meter.position (db)); };
    CHECK (near (reading.getPixelAt (20, yOf (13.0)), staple::tokens::colour::meterTrack));
    CHECK (near (reading.getPixelAt (16, yOf (13.0)), staple::tokens::colour::meterTrack));
    CHECK (near (reading.getPixelAt (23, yOf (13.0)), staple::tokens::colour::meterTrack));
    CHECK (reading.getPixelAt (30, yOf (13.0)).getAlpha() == 0);
    CHECK_FALSE (near (reading.getPixelAt (20, yOf (6.0)), staple::tokens::colour::meterTrack));
    // No scale: where the 6 dB label stood, only what's behind the meter.
    for (int x = 0; x < 14; ++x)
        CHECK (reading.getPixelAt (x, yOf (6.0)).getAlpha() == 0);
    // The number's row holds text.
    int lit = 0;
    for (int y = 0; y < plugkit::ui::meterNumberHeight; ++y)
        for (int x = 0; x < meter.getWidth(); ++x)
            lit += reading.getPixelAt (x, y).getAlpha() > 0 ? 1 : 0;
    CHECK (lit > 10);
}

TEST_CASE ("A meter caption stays centred below the bar when the reading changes")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Component meter;
    MeterLabel label { "Out" };
    for (int height : { 220, 420 })
    {
        const juce::Rectangle<int> column { 137, 12, 68, height };
        label.place (meter, column);
        label.setText ("Removed");
        CHECK (label.getName() == "REMOVED");
        CHECK (label.textWidth() <= label.getWidth());
        CHECK (label.getBounds().getCentreX() == meter.getBounds().getCentreX());
        CHECK (meter.getBottom() == label.getY());
        CHECK (label.getBottom() == column.getBottom());
        CHECK (label.getHeight() == MeterLabel::lineHeight);
        CHECK_FALSE (label.hitTest (10, 5));
        label.setText ("Out");
    }
}

TEST_CASE ("A meter label is named by its text in uppercase, and is hidden from a screen reader")
{
    juce::ScopedJuceInitialiser_GUI juce;
    MeterLabel label { "Gate" };
    CHECK (label.getName() == "GATE");
    CHECK_FALSE (label.isAccessible());
    CHECK (label.getAccessibilityHandler() == nullptr);
    CHECK (label.textWidth() > 0);
}

// Renders the meters for checking by hand against comp1's expanded-gain-reduction-meters screen
// (harness::writeSnapshot): the compressor's at 18 dB of Gain Reduction and the Gate's at 20 dB, both held.
TEST_CASE ("Gain Reduction meter snapshot: two stages reading", "[.screens]")
{
    Host host;
    host.fixTickSeconds (1.0e-9); // ticks all but no time long, so the meters hold what they read
    auto& compressor = host.showing<GainReductionMeter> ("Gain Reduction");
    auto& gate = host.showing<GainReductionMeter> ("Gate Gain Reduction");
    host.processor.play ({ .gainReductionDb = 18.0, .gateGainReductionDb = 20.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return compressor.shownDb() > 17.9 && gate.shownDb() > 19.9; }));
    harness::writeSnapshot (*host.editor, "gain-reduction-meters", { 0, 0, 80, 400 });
}

// Renders the Gate's meter at 40 dB of Gain Reduction on the default 24 dB scale, on 48 dB and on 90 dB, side by side
// (harness::writeSnapshot), to check the labels and the bar by hand.
TEST_CASE ("Gain Reduction meter snapshot: one reading on a 24, 48 and 90 dB scale", "[.screens]")
{
    Host host;
    host.fixTickSeconds (1.0e-9); // ticks all but no time long, so the meters hold what they read
    auto& deep = host.showing<GainReductionMeter> ("Gate Gain Reduction (90 dB scale)");
    host.processor.play ({ .gateGainReductionDb = 40.0 }, 8);
    REQUIRE (host.settleUntil ([&] { return deep.shownDb() > 39.9; }));
    harness::writeSnapshot (*host.editor, "gain-reduction-meter-scales", { 40, 0, 120, 400 });
}
