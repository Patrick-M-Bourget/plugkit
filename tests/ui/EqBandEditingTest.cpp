// The EQ display's editing lifted from eq1 (BandParameters, BandEditing, BandMenu, BandClipboard) over a plugin's own
// parameters: a set of 6 Bands with eq1's parameter IDs, ranges and Shape and Placement choices, and a fixed Band 1
// whose only parameter is a Frequency of its own (reverb1's Low Cut).

#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/eq/BandClipboard.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/BandMenu.h"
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

TEST_CASE ("BandParameters reads each Band from its plugin's own IDs; a fixed Band's missing fields from its settings")
{
    Host host;
    const auto lowCut = host.parameters.read (1);
    CHECK (lowCut.eq.inUse);
    CHECK (lowCut.eq.shape == plugkit::Shape::LowCut);
    CHECK_THAT (lowCut.eq.frequency, WithinRel (20.0, 1.0e-4));
    CHECK_FALSE (host.parameters.read (2).eq.inUse);
    CHECK (host.parameters.isFixed (1));
    CHECK (host.parameters.find (1, eq::field::gain) == nullptr);
    CHECK (host.parameters.find (3, eq::field::gain) != nullptr);
}

TEST_CASE ("BandEditing adds into the lowest free slot, never over a fixed Band, and says when all are in use")
{
    Host host;
    CHECK (host.editing.freeSlots() == 5);
    const auto added = host.editing.add (500.0, 4.0);
    REQUIRE (added == 2);
    const auto band = host.editing.band (2);
    CHECK (band.eq.inUse);
    CHECK (band.eq.shape == plugkit::Shape::Bell);
    CHECK_THAT (band.eq.frequency, WithinRel (500.0, 1.0e-3));
    CHECK_THAT (band.eq.gain, WithinAbs (4.0, 1.0e-3));
    for (int i = 0; i < 4; ++i)
        CHECK (host.editing.add (1000.0 * (i + 1), 0.0));
    CHECK (host.editing.isFull());
    CHECK_FALSE (host.editing.add (100.0, 0.0));
    // Delete frees a slot; the fixed Band stays.
    host.editing.deleteBands ({ 1, 3 });
    CHECK (host.editing.band (1).eq.inUse);
    CHECK_FALSE (host.editing.band (3).eq.inUse);
    CHECK (host.editing.freeSlots() == 1);
}


TEST_CASE ("BandEditing edges: Split takes the lowest Frequencies when slots are short, Right halves in that order, Lefts by slot, one undo step")
{
    Host host;
    REQUIRE (host.editing.add (1500.0, 0.0) == 2);
    REQUIRE (host.editing.add (500.0, -6.0) == 3);
    REQUIRE (host.editing.add (4000.0, 0.0) == 4);
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (1500.0, 1.0e-3));
    // Slot 5 is untouched and reads the default Frequency.
    CHECK_THAT (host.editing.band (5).eq.frequency, WithinRel (1000.0, 1.0e-3));
    auto plain = [] (const juce::RangedAudioParameter* p) { return static_cast<double> (p->convertFrom0to1 (p->getValue())); };
    auto* q = host.parameters.find (3, "q");
    q->setValueNotifyingHost (q->convertTo0to1 (4.0f));
    auto* threshold = host.parameters.find (3, "threshold");
    threshold->setValueNotifyingHost (threshold->convertTo0to1 (-50.0f));
    auto* bypass = host.parameters.find (3, "bypass");
    bypass->setValueNotifyingHost (1.0f);
    CHECK_THAT (plain (host.parameters.find (3, "q")), WithinAbs (4.0, 1.0e-3));
    CHECK_THAT (plain (host.parameters.find (3, "threshold")), WithinAbs (-50.0, 1.0e-3));
    CHECK (plain (host.parameters.find (3, "bypass")) >= 0.5);
    host.editing.setDynamicRange (3, 6.0);
    const auto steps = host.history.undoSteps();

    REQUIRE (host.editing.split ({ 5, 4, 3, 2 }) == std::vector<int> { 2, 3 });
    CHECK (host.editing.band (2).eq.placement == plugkit::StereoPlacement::Left);
    CHECK (host.editing.band (3).eq.placement == plugkit::StereoPlacement::Left);
    CHECK (host.editing.band (4).eq.placement == plugkit::StereoPlacement::Stereo);
    CHECK (host.editing.band (5).eq.placement == plugkit::StereoPlacement::Right);
    CHECK_THAT (host.editing.band (5).eq.frequency, WithinRel (500.0, 1.0e-3));
    CHECK (host.editing.band (6).eq.placement == plugkit::StereoPlacement::Right);
    CHECK_THAT (host.editing.band (6).eq.frequency, WithinRel (1500.0, 1.0e-3));
    CHECK (host.editing.isFull());
    CHECK (host.history.undoSteps() == steps + 1);
    // The Right half copies every field but Placement, by normalised value: exact, not WithinAbs.
    for (const auto& name : host.parameters.fields())
    {
        if (name == "placement")
            continue;
        const auto* from = host.parameters.find (3, name);
        const auto* to = host.parameters.find (5, name);
        REQUIRE (from != nullptr);
        REQUIRE (to != nullptr);
        CHECK (to->getValue() == from->getValue());
    }
    // A split of the fixed Band alone splits nothing.
    REQUIRE (host.editing.split ({ 1 }).empty());
    host.history.undo();
    CHECK (host.editing.band (2).eq.placement == plugkit::StereoPlacement::Stereo);
    CHECK (host.editing.band (3).eq.placement == plugkit::StereoPlacement::Stereo);
    CHECK_FALSE (host.editing.band (5).eq.inUse);
    CHECK_FALSE (host.editing.band (6).eq.inUse);
    CHECK (host.editing.freeSlots() == 2);
}

TEST_CASE ("BandEditing edges: Paste with too few slots keeps the given order and resets a reused slot; Clear Dynamics skips a Cut")
{
    Host host;
    REQUIRE (host.editing.add (100.0, 0.0) == 2);
    REQUIRE (host.editing.add (200.0, 0.0) == 3);
    REQUIRE (host.editing.add (300.0, 0.0) == 4);
    auto plain = [] (const juce::RangedAudioParameter* p) { return static_cast<double> (p->convertFrom0to1 (p->getValue())); };
    // Slot 6 is free but holds Q 4 and a Threshold of -50.
    auto* q = host.parameters.find (6, "q");
    q->setValueNotifyingHost (q->convertTo0to1 (4.0f));
    auto* threshold = host.parameters.find (6, "threshold");
    threshold->setValueNotifyingHost (threshold->convertTo0to1 (-50.0f));
    const auto steps = host.history.undoSteps();

    const auto pasted = host.editing.paste ({
        { { "frequency", 800.0 }, { "gain", 3.0 } },
        { { "frequency", 4000.0 } },
        { { "frequency", 300.0 }, { "in_use", 0.0 } }
    });
    // The lowest-Frequency copies (300 and 800), kept in the order given: the 800-Hz Band first.
    REQUIRE (pasted == std::vector<int> { 5, 6 });
    CHECK_THAT (host.editing.band (5).eq.frequency, WithinRel (800.0, 1.0e-3));
    CHECK_THAT (host.editing.band (5).eq.gain, WithinAbs (3.0, 1.0e-3));
    const auto band6 = host.editing.band (6);
    CHECK (band6.eq.inUse);
    CHECK_THAT (band6.eq.frequency, WithinRel (300.0, 1.0e-3));
    CHECK (band6.eq.shape == plugkit::Shape::Bell);
    CHECK_THAT (band6.eq.gain, WithinAbs (0.0, 1.0e-3));
    CHECK_THAT (band6.eq.q, WithinAbs (1.0, 1.0e-3));
    CHECK_THAT (plain (host.parameters.find (6, "threshold")), WithinAbs (-30.0, 1.0e-3));
    CHECK (host.history.undoSteps() == steps + 1);

    // Every slot is in use: a paste of one Band returns nothing.
    REQUIRE (host.editing.paste ({ { { "frequency", 100.0 } } }).empty());

    // Clear Dynamics on a Bell resets its range, Threshold and Dynamics Bypass; a Cut is left alone.
    host.editing.setDynamicRange (2, 6.0);
    auto* dynamicsBypass = host.parameters.find (2, "dynamics_bypass");
    dynamicsBypass->setValueNotifyingHost (1.0f);
    host.editing.setShape (3, plugkit::Shape::LowCut);
    host.editing.setDynamicRange (3, 6.0);
    host.editing.clearDynamics ({ 2, 3 });
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (0.0, 1.0e-6));
    CHECK_FALSE (host.editing.band (2).dynamicsBypass);
    CHECK_THAT (host.editing.band (3).dynamicRange, WithinAbs (6.0, 1.0e-3));
}

TEST_CASE ("A drag moves the fixed Band's Frequency on its own parameter, and every dragged Band stops together at a range's edge")
{
    Host host;
    host.editing.add (1000.0, 0.0);
    host.editing.beginDrag ({ 1, 2 });
    host.editing.dragBy (2.0, 3.0);
    host.editing.endDrag();
    CHECK_THAT (host.processor.state.getParameter ("low_cut")->convertFrom0to1 (host.processor.state.getParameter ("low_cut")->getValue()),
                WithinRel (40.0, 1.0e-3));
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (2000.0, 1.0e-3));
    CHECK_THAT (host.editing.band (2).eq.gain, WithinAbs (3.0, 1.0e-3));
    // The Low Cut can't go below 10 Hz, so Band 2 stops at a quarter of where it was too.
    host.editing.beginDrag ({ 1, 2 });
    host.editing.dragBy (0.01, 0.0);
    host.editing.endDrag();
    CHECK_THAT (host.editing.band (1).eq.frequency, WithinRel (10.0, 1.0e-3));
    CHECK_THAT (host.editing.band (2).eq.frequency, WithinRel (500.0, 1.0e-3));
}

TEST_CASE ("A fixed Band keeps its Shape and Placement and can't be split; Copy and Paste carry Bands by field")
{
    Host host;
    host.editing.add (800.0, -5.0);
    host.editing.setShape ({ 1, 2 }, plugkit::Shape::HighShelf);
    CHECK (host.editing.band (1).eq.shape == plugkit::Shape::LowCut);
    CHECK (host.editing.band (2).eq.shape == plugkit::Shape::HighShelf);
    host.editing.setDynamicRange (2, 6.0);

    const eq::ClipboardFormat format { .type = "testBands", .version = 1 };
    const auto text = eq::copiedText (format, host.editing, { 1, 2 });
    const auto copied = eq::clipboardBands (format, text);
    REQUIRE (copied.size() == 2);
    CHECK_THAT (copied[1].at ("dynamic_range"), WithinAbs (6.0, 1.0e-3));
    CHECK (eq::clipboardBands ({ .type = "otherBands" }, text).empty());

    const auto pasted = host.editing.paste (copied);
    REQUIRE (pasted == std::vector<int> { 3, 4 });
    // The Low Cut pasted as a Band of its own: a Low Cut at its Frequency.
    CHECK (host.editing.band (3).eq.shape == plugkit::Shape::LowCut);
    CHECK_THAT (host.editing.band (3).eq.frequency, WithinRel (20.0, 1.0e-3));
    CHECK (host.editing.band (4).eq.shape == plugkit::Shape::HighShelf);
    CHECK_THAT (host.editing.band (4).dynamicRange, WithinAbs (6.0, 1.0e-3));

    const auto lefts = host.editing.split ({ 1, 4 });
    CHECK (lefts == std::vector<int> { 4 });
    CHECK (host.editing.band (4).eq.placement == plugkit::StereoPlacement::Left);
    CHECK (host.editing.band (5).eq.placement == plugkit::StereoPlacement::Right);
    CHECK (host.editing.band (5).eq.shape == plugkit::Shape::HighShelf);
}

TEST_CASE ("Clear Dynamics resets the extra dynamics fields; each menu edit is one undo step")
{
    Host host;
    host.editing.add (800.0, -5.0);
    host.editing.setDynamicRange (2, 6.0);
    auto* threshold = host.parameters.find (2, "threshold");
    threshold->setValueNotifyingHost (threshold->convertTo0to1 (-50.0f));
    host.editing.clearDynamics ({ 2 });
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (host.parameters.value (2, "threshold", 0.0), WithinAbs (-30.0, 1.0e-3));
    host.history.undo();
    CHECK_THAT (host.editing.band (2).dynamicRange, WithinAbs (6.0, 1.0e-3));
}

TEST_CASE ("The Band menu on a fixed Band offers no Shape, Placement, Cut, Bypass without a parameter, or Delete")
{
    Host host;
    auto menuFor = [&] (std::vector<int> selection) {
        return eq::BandMenu { .editing = host.editing, .selection = std::move (selection), .stereoPlacementAvailable = true,
                              .deleteSelection = [] {}, .select = [] (std::vector<int>) {}, .copyToClipboard = [] (const juce::String&) {} }
            .build();
    };
    const auto enabled = [] (const juce::PopupMenu& menu, const juce::String& text) {
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (it.getItem().text == text)
                return it.getItem().isEnabled;
        return false;
    };
    const auto fixed = menuFor ({ 1 });
    CHECK_FALSE (enabled (fixed, "Shape"));
    CHECK_FALSE (enabled (fixed, "Stereo Placement"));
    CHECK_FALSE (enabled (fixed, "Cut"));
    CHECK_FALSE (enabled (fixed, "Delete"));
    CHECK_FALSE (enabled (fixed, "Bypass")); // the Low Cut has no Bypass parameter
    host.editing.add (500.0, 0.0);
    const auto free = menuFor ({ 2 });
    CHECK (enabled (free, "Shape"));
    CHECK (enabled (free, "Delete"));
    CHECK_FALSE (enabled (free, "Clear Dynamics"));
}

TEST_CASE ("A Band with a Gain mapping draws its parameter's value as dB and writes a drag back through it")
{
    Host host;
    auto& p = host.parameters;
    // Band 3's Gain parameter read as half the dB drawn (a stand-in for reverb1's decay multipliers).
    p.setGainMapping (3, { .toDb = [] (double plain) { return 2.0 * plain; }, .fromDb = [] (double db) { return db / 2.0; } });
    const auto plainGain = [&p] { return static_cast<double> (p.find (3, eq::field::gain)->convertFrom0to1 (p.find (3, eq::field::gain)->getValue())); };
    const auto slot = host.editing.add (1000.0, 10.0);
    REQUIRE (slot == 2);
    const auto third = host.editing.add (2000.0, 10.0);
    REQUIRE (third == 3);
    CHECK_THAT (plainGain(), WithinAbs (5.0, 1.0e-4));
    CHECK_THAT (host.editing.band (3).eq.gain, WithinAbs (10.0, 1.0e-4));
    CHECK_THAT (p.gainDbOf (2, 4.0), WithinAbs (4.0, 0.0)); // no mapping: the identity

    host.editing.beginDrag ({ 3 });
    host.editing.dragBy (1.0, 4.0);
    host.editing.endDrag();
    CHECK_THAT (plainGain(), WithinAbs (7.0, 1.0e-4));
    // The range's edge as drawn: 30 stored is 60 dB.
    host.editing.beginDrag ({ 3 });
    host.editing.dragBy (1.0, 100.0);
    host.editing.endDrag();
    CHECK_THAT (plainGain(), WithinAbs (30.0, 1.0e-4));
    CHECK_THAT (host.editing.band (3).eq.gain, WithinAbs (60.0, 1.0e-4));
    host.editing.invertGain ({ 3 });
    CHECK_THAT (plainGain(), WithinAbs (-30.0, 1.0e-4));
}

TEST_CASE ("An extra field set on add only when asked keeps its slot's value as a Band is added there; Paste and Clear Dynamics still set it")
{
    juce::ScopedJuceInitialiser_GUI juce;
    BandsProcessor processor;
    plugkit::ui::EditHistory history { processor };
    eq::BandParameters parameters { processor.state, slots, eqtest::bandId, { { .name = "threshold", .defaultValue = -30.0, .setOnAdd = false } } };
    eq::BandEditing editing { parameters, history };
    auto* threshold = processor.state.getParameter ("band2_threshold");
    threshold->setValueNotifyingHost (threshold->convertTo0to1 (-50.0f));

    REQUIRE (editing.add (500.0, 0.0) == 2);
    CHECK_THAT (parameters.value (2, "threshold", 0.0), WithinAbs (-50.0, 1.0e-4));
    editing.clearDynamics ({ 2 });
    CHECK_THAT (parameters.value (2, "threshold", 0.0), WithinAbs (-30.0, 1.0e-4));

    threshold = processor.state.getParameter ("band3_threshold");
    threshold->setValueNotifyingHost (threshold->convertTo0to1 (-50.0f));
    REQUIRE (editing.paste ({ eq::CopiedBand { { "frequency", 800.0 } } }) == std::vector<int> { 3 });
    CHECK_THAT (parameters.value (3, "threshold", 0.0), WithinAbs (-30.0, 1.0e-4));
}

TEST_CASE ("Detector mapping restricts shape choices, wake-up and group activation to the intended filter")
{
    Host host;
    auto& state = host.processor.state;
    eq::BandParameters bands (state, 2, [] (int slot, const juce::String& name) -> juce::String {
        if (slot == 1) return name == eq::field::frequency ? "low_cut" : "";
        if (name == eq::field::frequency || name == eq::field::q || name == eq::field::gain) return "band2_" + name;
        return {};
    });
    bands.setFixed (1, eqtest::lowCutBand());
    bands.setFixed (2, {});
    bands.setDetector (1, *state.getParameter ("band2_bypass"));
    bands.setDetector (2, *state.getParameter ("band3_bypass"), state.getParameter ("band2_placement"));
    eq::BandEditing edit (bands, host.history);
    edit.setShape (2, plugkit::Shape::Notch);
    edit.scaleQ ({ 1, 2 }, 2);
    edit.nudge ({ 1, 2 }, 1, 1);
    CHECK (bands.read (1).eq.bypass);
    CHECK (bands.read (2).eq.bypass);
    CHECK (host.history.undoSteps() == 0);
    edit.setShape (2, plugkit::Shape::HighShelf);
    CHECK_FALSE (bands.read (2).eq.bypass);
    CHECK (bands.read (2).eq.shape == plugkit::Shape::HighShelf);
    CHECK (host.history.undoSteps() == 1);
    host.history.undo();
    CHECK (bands.read (2).eq.bypass);
    CHECK (bands.read (2).eq.shape == plugkit::Shape::Bell);
    edit.scaleQ (2, 2);
    CHECK_FALSE (bands.read (2).eq.bypass);
    CHECK_THAT (bands.read (2).eq.q, WithinRel (2.0, 1.0e-4));
    host.history.undo();
    CHECK (bands.read (2).eq.bypass);
}
