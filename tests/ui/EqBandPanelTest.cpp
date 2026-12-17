// The Band panel lifted from eq1 (BandPanel, DynamicRangeRing) over a plugin that is not eq1: 6 Bands, Band 1 a fixed Low
// Cut on a parameter of its own (EqBands.h). eq1's own Band panel tests keep covering the rest once eq1 runs on it.

#include "EqBands.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/eq/BandPanel.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <atomic>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace eq = plugkit::ui::eq;

namespace
{
class PanelProcessor final : public eqtest::BandsProcessor
{
public:
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
};

class PanelEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host, public eq::EqHost
{
public:
    explicit PanelEditor (PanelProcessor& p) : AudioProcessorEditor (p), tick (p), history (p), parameters (p.state, eqtest::slots, eqtest::bandId),
                                                editing (parameters, history)
    {
        parameters.setFixed (1, eqtest::lowCutBand());
        panel = std::make_unique<eq::BandPanel> (*this, editing);
        addAndMakeVisible (*panel);
        setSize (900, 400);
    }
    ~PanelEditor() override { panel.reset(); }

    plugkit::ui::EditorTick& editorTick() override { return tick; }
    plugkit::ui::EditHistory& editHistory() override { return history; }
    double sampleRate() const override { return 48000.0; }
    void setMeteredBand (int slot) override { metered = slot; }
    void paint (juce::Graphics& g) override { g.fillAll (staple::tokens::colour::bg0); }
    void resized() override { panel->setAnchor ({ getWidth() / 2, getHeight() - 20 }); }

    plugkit::ui::EditorTick tick;
    plugkit::ui::EditHistory history;
    eq::BandParameters parameters;
    eq::BandEditing editing;
    std::unique_ptr<eq::BandPanel> panel;
    int metered = -1;
};

juce::AudioProcessorEditor* PanelProcessor::createEditor() { return new PanelEditor (*this); }

// A plugin's own dynamics section: what the panel tells it.
struct Section final : eq::BandDynamicsSection
{
    void show (int slot) override { shown = slot; }
    void setBandColour (juce::Colour) override {}
    int shown = -1;
};

struct Host : harness::OpenEditor<PanelProcessor>
{
    PanelEditor& ed() { return dynamic_cast<PanelEditor&> (*editor); }
    eq::BandPanel& panel() { return *ed().panel; }

    juce::Component& control (const juce::String& title)
    {
        auto* found = harness::findChild<juce::Component> (panel(), [&title] (juce::Component& c) { return c.getTitle() == title; });
        INFO ("No panel control is titled " << title);
        REQUIRE (found != nullptr);
        return *found;
    }
    void addBell (int slot, float frequency)
    {
        const auto id = [slot] (const char* name) { return "band" + juce::String (slot) + "_" + name; };
        set (id ("frequency"), frequency);
        set (id ("gain"), 3.0f);
        set (id ("in_use"), 1.0f);
        settle();
    }
};
} // namespace

TEST_CASE ("The Band panel on a fixed Band offers only what the Band has a parameter for: Frequency")
{
    Host host;
    host.set ("low_cut", 120.0f);
    host.panel().show (1);
    host.settle();
    REQUIRE (host.panel().isVisible());

    auto& frequency = dynamic_cast<juce::Slider&> (host.control ("Low Cut"));
    CHECK (frequency.isEnabled());
    CHECK_THAT (frequency.getValue(), WithinRel (120.0, 1.0e-4));
    frequency.setValue (300.0, juce::sendNotificationSync);
    CHECK_THAT (host.value ("low_cut"), WithinRel (300.0f, 1.0e-3f));

    for (const auto* title : { "Band 1 Gain", "Band 1 Q", "Band 1 Slope", "Band 1 Shape", "Band 1 Stereo Placement", "Band 1 Bypass", "Band 1 Delete", "Band 1 Solo" })
    {
        INFO (title);
        CHECK_FALSE (host.control (title).isEnabled());
    }
    // No Dynamic Range parameter: no ring.
    auto* ring = harness::findChild<eq::DynamicRangeRing> (host.panel());
    REQUIRE (ring != nullptr);
    CHECK_FALSE (ring->isVisible());
}

TEST_CASE ("The Band panel on a Band with eq1's fields attaches each, and its arrows step through the Bands by Frequency, fixed ones too")
{
    Host host;
    host.addBell (3, 1000.0f);
    host.addBell (2, 4000.0f);
    host.panel().show (3);
    host.settle();
    for (const auto* title : { "Band 3 Gain", "Band 3 Q", "Band 3 Shape", "Band 3 Bypass", "Band 3 Delete" })
    {
        INFO (title);
        CHECK (host.control (title).isEnabled());
    }
    CHECK (host.control ("Band 3 Dynamic Range").isVisible());
    CHECK (host.ed().metered == 3);
    CHECK_FALSE (host.control ("Band 3 Solo").isEnabled());

    std::vector<int> picked;
    host.panel().onSelectBand = [&picked] (int slot) { picked.push_back (slot); };
    dynamic_cast<juce::Button&> (host.control ("Previous Band")).onClick();
    dynamic_cast<juce::Button&> (host.control ("Next Band")).onClick();
    CHECK (picked == std::vector<int> { 1, 2 });

    dynamic_cast<juce::Button&> (host.control ("Band 3 Delete")).onClick();
    host.settle();
    CHECK (host.value ("band3_in_use") == 0.0f);
    CHECK_FALSE (host.panel().isVisible());
}

TEST_CASE ("Band panel edges: the arrows go by Frequency, the lower slot first on a tie, wrapping, past Bands not in use")
{
    Host host;
    host.addBell (3, 1000.0f);
    host.addBell (2, 4000.0f);
    host.addBell (5, 4000.0f);
    host.set ("band4_frequency", 2000.0f);
    host.settle();

    std::vector<int> picked;
    host.panel().onSelectBand = [&picked] (int slot) { picked.push_back (slot); };
    const auto click = [&host, &picked] (int slot, const juce::String& button) {
        host.panel().show (slot);
        host.settle();
        picked.clear();
        dynamic_cast<juce::Button&> (host.control (button)).onClick();
        return picked;
    };
    CHECK (click (3, "Next Band") == std::vector<int> { 2 });
    CHECK (click (3, "Previous Band") == std::vector<int> { 1 });
    CHECK (click (2, "Next Band") == std::vector<int> { 5 });
    CHECK (click (5, "Next Band") == std::vector<int> { 1 });
    CHECK (click (5, "Previous Band") == std::vector<int> { 2 });
    CHECK (click (1, "Previous Band") == std::vector<int> { 5 });
    CHECK (click (4, "Next Band") == std::vector<int> { 1 });
    CHECK (click (4, "Previous Band") == std::vector<int> { 1 });

    host.panel().onSelectBand = nullptr;
    host.panel().show (3);
    host.settle();
    dynamic_cast<juce::Button&> (host.control ("Next Band")).onClick();
    CHECK (host.panel().shownSlot() == 2);
}

TEST_CASE ("Band panel edges: the panel sits on its anchor's bottom centre, its slab under the bell, and hides on Band 0")
{
    Host host;
    host.addBell (3, 1000.0f);
    host.panel().show (3);
    host.settle();

    // bell, from Tokens.h.
    const int bell = 22;
    CHECK (host.panel().getBounds() == juce::Rectangle<int> (204, 243, 492, 137));
    CHECK (host.panel().slabBounds() == juce::Rectangle<int> (204, 243 + bell, 492, 137 - bell));

    host.ed().setSize (1000, 500);
    CHECK (host.panel().getBounds() == juce::Rectangle<int> (254, 343, 492, 137));

    host.panel().show (0);
    host.settle();
    CHECK_FALSE (host.panel().isVisible());
    CHECK (host.panel().shownSlot() == 0);
    CHECK (host.ed().metered == 0);
}

TEST_CASE ("A plugin's dynamics section opens between Gain and Q on a Dynamic Band, and the panel has no section without one")
{
    Host host;
    host.addBell (2, 1000.0f);
    host.set ("band2_dynamic_range", -6.0f);
    host.panel().show (2);
    host.settleAnimations();
    // Without a section: the icons show, but no chevron, and the panel keeps its width.
    CHECK (host.control ("Band 2 Clear Dynamics").isShowing());
    CHECK_FALSE (host.control ("Hide Band 2 dynamics").isVisible());
    CHECK (host.panel().getWidth() == eq::BandPanel::width);

    auto owned = std::make_unique<Section>();
    auto& section = *owned;
    host.panel().setDynamicsSection (std::move (owned));
    host.settleAnimations (400);
    CHECK (section.shown == 2);
    CHECK (section.isVisible());
    CHECK (host.control ("Hide Band 2 dynamics").isVisible());
    CHECK (host.panel().getWidth() == eq::BandPanel::openWidth);
}

namespace
{
// A Live Gain host: the stored Live Gain, whether any audio has played, and the Global Bypass as it is held.
class LiveHost final : public eq::EqHost
{
public:
    explicit LiveHost (plugkit::ui::EditHistory& history) : history_ (history) {}
    plugkit::ui::EditHistory& editHistory() override { return history_; }
    double sampleRate() const override { return 48000.0; }
    double liveGainDb (int /*slot*/) const override { return live; }
    bool hasProcessedAudio() const override { return audio; }
    const std::atomic<float>* globalBypass() const override { return bypass; }

    // The stored Live Gain (as heard), whether any audio has played, and the Global Bypass's raw value, or nullptr.
    double live = 0.0;
    bool audio = true;
    const std::atomic<float>* bypass = nullptr;

private:
    plugkit::ui::EditHistory& history_;
};
} // namespace

TEST_CASE ("Dynamic Range Ring: the Live Gain is drawn unscaled from the knob, only past 0.05 dB and only while heard")
{
    Host host;
    LiveHost liveHost (host.ed().history);
    staple::Knob gain { staple::tokens::knob::gain, "Gain" };
    gain.setRange (-30.0, 30.0);
    gain.setValue (6.0);
    eq::DynamicRangeRing ring (liveHost, host.ed().editing, gain);

    liveHost.live = 8.0;
    ring.show (0);
    CHECK_FALSE (ring.liveValue().has_value());
    CHECK_FALSE (ring.bypassed());

    host.addBell (2, 1000.0f);
    ring.show (2);

    // Gain Scale 1: the movement over the stored knob, unscaled, only past 0.05 dB.
    liveHost.live = 6.06;
    REQUIRE (ring.liveValue().has_value());
    CHECK_THAT (*ring.liveValue(), WithinAbs (6.06, 1.0e-9));
    liveHost.live = 6.04;
    CHECK_FALSE (ring.liveValue().has_value());
    liveHost.live = 5.94;
    REQUIRE (ring.liveValue().has_value());
    CHECK_THAT (*ring.liveValue(), WithinAbs (5.94, 1.0e-9));

    liveHost.audio = false;
    CHECK_FALSE (ring.liveValue().has_value());
    liveHost.audio = true;
    liveHost.live = 8.0;
    REQUIRE (ring.liveValue().has_value());
    CHECK_THAT (*ring.liveValue(), WithinAbs (8.0, 1.0e-9));

    // Gain Scale 0.5: the movement is added to the stored Gain and divided by the scale.
    host.ed().parameters.gainScale = [] { return 0.5; };
    liveHost.live = 1.0;
    REQUIRE (ring.liveValue().has_value());
    CHECK_THAT (*ring.liveValue(), WithinAbs (2.0, 1.0e-9));

    host.ed().parameters.gainScale = [] { return 0.0; };
    liveHost.live = 1.0;
    CHECK_FALSE (ring.liveValue().has_value());

    host.ed().parameters.gainScale = [] { return 1.0; };
    liveHost.live = 8.0;

    // Global Bypass at 0.5: none; just under, it is drawn.
    std::atomic<float> global { 0.5f };
    liveHost.bypass = &global;
    CHECK_FALSE (ring.liveValue().has_value());
    global.store (0.49f);
    REQUIRE (ring.liveValue().has_value());
    CHECK_THAT (*ring.liveValue(), WithinAbs (8.0, 1.0e-9));
    liveHost.bypass = nullptr;

    // Band 2's Bypass: none, and the ring is not bypassed.
    host.set ("band2_bypass", 1.0f);
    CHECK_FALSE (ring.liveValue().has_value());
    CHECK_FALSE (ring.bypassed());
    host.set ("band2_bypass", 0.0f);

    // Dynamics Bypass: none, and the ring is bypassed.
    host.set ("band2_dynamics_bypass", 1.0f);
    CHECK_FALSE (ring.liveValue().has_value());
    CHECK (ring.bypassed());
}

TEST_CASE ("Dynamic Range Ring: show attaches it to the shown Band's Dynamic Range, and to none without one")
{
    Host host;
    LiveHost liveHost (host.ed().history);
    staple::Knob gain { staple::tokens::knob::gain, "Gain" };
    gain.setRange (-30.0, 30.0);
    gain.setValue (6.0);
    eq::DynamicRangeRing ring (liveHost, host.ed().editing, gain);

    host.set ("band2_dynamic_range", -6.0f);
    ring.show (2);
    CHECK (ring.hasParameter());
    CHECK (ring.setsRange());
    CHECK_THAT (ring.getValue(), WithinAbs (-6.0, 1.0e-3));
    CHECK (ring.getTitle() == "Band 2 Dynamic Range");

    ring.setValue (-12.0, juce::sendNotificationSync);
    CHECK_THAT (host.value ("band2_dynamic_range"), WithinAbs (-12.0f, 1.0e-3f));

    ring.show (3);
    CHECK_THAT (ring.getValue(), WithinAbs (0.0, 1.0e-9));
    CHECK (ring.getTitle() == "Band 3 Dynamic Range");
    ring.setValue (4.0, juce::sendNotificationSync);
    CHECK_THAT (host.value ("band3_dynamic_range"), WithinAbs (4.0f, 1.0e-3f));
    CHECK_THAT (host.value ("band2_dynamic_range"), WithinAbs (-12.0f, 1.0e-3f));

    ring.show (1);
    CHECK_FALSE (ring.hasParameter());
    CHECK_FALSE (ring.setsRange());

    ring.show (0);
    CHECK_FALSE (ring.hasParameter());
    CHECK_FALSE (ring.setsRange());
}
