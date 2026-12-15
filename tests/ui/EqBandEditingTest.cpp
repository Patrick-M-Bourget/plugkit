// The EQ display's editing lifted from eq1 (BandParameters, BandEditing, BandMenu, BandClipboard) over a plugin's own
// parameters: a set of 6 Bands with eq1's parameter IDs, ranges and Shape and Placement choices, and a fixed Band 1
// whose only parameter is a Frequency of its own (reverb1's Low Cut).

#include "plugkit/ui/EditHistory.h"
#include "plugkit/ui/eq/BandClipboard.h"
#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/BandMenu.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <memory>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace eq = plugkit::ui::eq;

namespace
{
constexpr int slots = 6;

// A plugin with Bands 2 to 6 as eq1 declares them, a Dynamic Range and a Threshold, and Band 1 as "low_cut" alone.
class BandsProcessor final : public juce::AudioProcessor
{
public:
    BandsProcessor() : state (*this, nullptr, "bands", layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        const juce::NormalisableRange<float> frequency (10.0f, 30000.0f, 0.0f, 0.2f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "low_cut", 1 }, "Low Cut", frequency, 20.0f));
        for (int slot = 2; slot <= slots; ++slot)
        {
            const auto id = [slot] (const char* name) { return juce::ParameterID { "band" + juce::String (slot) + "_" + name, 1 }; };
            const auto name = "Band " + juce::String (slot);
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("in_use"), name + " In Use", false),
                        std::make_unique<juce::AudioParameterBool> (id ("bypass"), name + " Bypass", false),
                        std::make_unique<juce::AudioParameterChoice> (id ("shape"), name + " Shape", eq::shapeNames(), 0),
                        std::make_unique<juce::AudioParameterFloat> (id ("frequency"), name + " Frequency", frequency, 1000.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("gain"), name + " Gain", juce::NormalisableRange<float> (-30.0f, 30.0f), 0.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("q"), name + " Q", juce::NormalisableRange<float> (0.025f, 40.0f, 0.0f, 0.3f), 1.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("slope"), name + " Slope", juce::NormalisableRange<float> (6.0f, 96.0f), 12.0f),
                        std::make_unique<juce::AudioParameterBool> (id ("brickwall"), name + " Brickwall", false),
                        std::make_unique<juce::AudioParameterChoice> (id ("placement"), name + " Placement", eq::placementNames(), 0),
                        std::make_unique<juce::AudioParameterFloat> (id ("dynamic_range"), name + " Dynamic Range", juce::NormalisableRange<float> (-30.0f, 30.0f), 0.0f),
                        std::make_unique<juce::AudioParameterBool> (id ("dynamics_bypass"), name + " Dynamics Bypass", false),
                        std::make_unique<juce::AudioParameterFloat> (id ("threshold"), name + " Threshold", juce::NormalisableRange<float> (-80.0f, 0.0f), -30.0f));
        }
        return layout;
    }

    const juce::String getName() const override { return "Bands"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

struct Host
{
    juce::ScopedJuceInitialiser_GUI juce;
    BandsProcessor processor;
    plugkit::ui::EditHistory history { processor };
    eq::BandParameters parameters { processor.state, slots,
                                    [] (int slot, const juce::String& name) -> juce::String {
                                        if (slot == 1)
                                            return name == eq::field::frequency ? "low_cut" : "";
                                        return "band" + juce::String (slot) + "_" + name;
                                    },
                                    { { "threshold", -30.0 } } };
    eq::BandEditing editing { parameters, history };

    Host() { parameters.setFixed (1, { .shape = plugkit::Shape::LowCut, .frequency = 20.0, .q = 0.7, .slope = 12.0 }); }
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
