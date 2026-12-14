// New in plugkit: the Loudness Panel (LoudnessPanel.h) against a test source standing in for a plugin's processor over a
// loudness::Tap: its scale round the Target, the number and its colour, the reading and scale chips, pause and restart,
// the plugin's Target chip in its slot, and where it lays things out standing and lying.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/Tokens.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using plugkit::loudness::Reading;
using plugkit::ui::LoudnessPanel;

namespace
{
namespace colour = staple::tokens::colour;

class PanelProcessor final : public plugkit::test::TestProcessor, public plugkit::ui::LoudnessSource
{
public:
    Reading playing;
    double targetLufs = -std::numeric_limits<double>::infinity();
    int restarts = 0;
    bool paused = false;

    Reading readLoudness() override { return playing; }
    void restartLoudness() override
    {
        ++restarts;
        playing = {};
    }
    double loudnessTargetLufs() const override { return targetLufs; }
    bool canPauseLoudness() const override { return true; }
    void pauseLoudness (bool p) override { paused = p; }
    bool loudnessPaused() const override { return paused; }

    juce::AudioProcessorEditor* createEditor() override;
};

class PanelEditor final : public juce::AudioProcessorEditor, public plugkit::ui::EditorTick::Host
{
public:
    explicit PanelEditor (PanelProcessor& p)
        : AudioProcessorEditor (p),
          tick (p),
          standing (p, { .orientation = LoudnessPanel::Orientation::standing, .targetShortName = [] { return juce::String ("Strm"); } }),
          lying (p, { .orientation = LoudnessPanel::Orientation::lying, .targetShortName = {} })
    {
        standing.setTargetChip (&target);
        addAndMakeVisible (standing);
        addAndMakeVisible (lying);
        setSize (700, 500);
    }
    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    void resized() override
    {
        standing.setBounds (10, 10, LoudnessPanel::standingWidth, 420);
        lying.setBounds (150, 10, 520, LoudnessPanel::lyingHeight);
    }

    plugkit::ui::EditorTick tick;
    juce::TextButton target { "-14 (Strm)" };
    LoudnessPanel standing, lying;
};

juce::AudioProcessorEditor* PanelProcessor::createEditor() { return new PanelEditor (*this); }

using Host = harness::OpenEditor<PanelProcessor>;
PanelEditor& editorOf (Host& host) { return dynamic_cast<PanelEditor&> (*host.editor); }

Reading loud (double shortTerm, double momentary, double integrated)
{
    Reading r;
    r.shortTerm = shortTerm;
    r.momentary = momentary;
    r.integrated = integrated;
    r.range = 3.0;
    r.truePeak = 0.9;
    r.seconds = 20.0;
    return r;
}

const juce::String minus = juce::String::charToString (0x2212);
} // namespace

TEST_CASE ("The Loudness Panel's scale runs round the Target, 18 LU under to 9 over or 27 under to 18 over, or fixed from -36 to 0")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    // No Target: fixed whatever the choice.
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-36.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (0.0, 1.0e-9));
    host.processor.targetLufs = -14.0;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.target(), -14.0); }));
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-32.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (-5.0, 1.0e-9));
    CHECK_THAT (panel.position (-14.0), WithinAbs (18.0 / 27.0, 1.0e-9));
    CHECK (panel.scaleText() == "Strm +9");
    panel.setScale (LoudnessPanel::Scale::plus18);
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-41.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (4.0, 1.0e-9));
    CHECK (panel.scaleChip().getButtonText() == "Strm +18");
    panel.setScale (LoudnessPanel::Scale::absolute);
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-36.0, 1.0e-9));
    CHECK (panel.scaleText() == "Abs");
    CHECK (editorOf (host).lying.scaleText() == "+9");
}

TEST_CASE ("The Loudness Panel's number is the chosen reading, coloured against the Target")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    host.processor.playing = loud (-12.0, -10.0, -16.0);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.reading().shortTerm, -12.0); }));
    CHECK (panel.numberText() == minus + "12.0");
    CHECK (panel.readingChip().getButtonText() == "Short Term");
    CHECK (panel.colourOf (-12.0) == colour::text1);
    panel.setShown (LoudnessPanel::Shown::integrated);
    CHECK (panel.numberText() == minus + "16.0");
    CHECK (panel.readingChip().getButtonText() == "Integrated");
    panel.setShown (LoudnessPanel::Shown::momentary);
    CHECK (panel.numberText() == minus + "10.0");

    host.processor.targetLufs = -14.0;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.target(), -14.0); }));
    CHECK (panel.colourOf (-16.0) == colour::meter1);
    CHECK (panel.colourOf (-14.5) == colour::meter3);
    CHECK (panel.colourOf (-13.2) == colour::meter3);
    CHECK (panel.colourOf (-12.0) == colour::meterClip);
}

TEST_CASE ("The Loudness Panel's pause holds the source, and its restart restarts it")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    REQUIRE (panel.pauseButton().isVisible());
    // A press, as a click makes it: a toggle flips, then its onClick.
    const auto press = [] (juce::Button& button) {
        if (button.getClickingTogglesState())
            button.setToggleState (! button.getToggleState(), juce::dontSendNotification);
        button.onClick();
    };
    press (panel.pauseButton());
    REQUIRE (host.settleUntil ([&] { return host.processor.paused; }));
    CHECK (panel.pauseButton().getToggleState());
    press (panel.pauseButton());
    REQUIRE (host.settleUntil ([&] { return ! host.processor.paused; }));
    press (panel.restartButton());
    REQUIRE (host.settleUntil ([&] { return host.processor.restarts == 1; }));
}

TEST_CASE ("The Loudness Panel stands with its number over its bars and the Target chip at its foot, and lies with them at its right")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    auto& standing = editor.standing;
    CHECK (standing.numberArea().getBottom() <= standing.readingChip().getY());
    CHECK (standing.readingChip().getBottom() <= standing.barsArea().getY());
    CHECK (standing.barsArea().getBottom() <= standing.restartButton().getY());
    CHECK (editor.target.getParentComponent() == &standing);
    CHECK (editor.target.getY() >= standing.restartButton().getBottom());
    // S wider than M and I, side by side.
    const auto s = standing.barArea (LoudnessPanel::Shown::shortTerm), m = standing.barArea (LoudnessPanel::Shown::momentary),
               i = standing.barArea (LoudnessPanel::Shown::integrated);
    CHECK (s.getWidth() > m.getWidth());
    CHECK (m.getX() > s.getRight());
    CHECK (i.getX() > m.getRight());

    auto& lying = editor.lying;
    CHECK (lying.numberArea().getX() >= lying.barsArea().getRight());
    const auto ls = lying.barArea (LoudnessPanel::Shown::shortTerm), lm = lying.barArea (LoudnessPanel::Shown::momentary);
    CHECK (lm.getY() > ls.getBottom());
    CHECK (ls.getWidth() > 100.0f);
}

TEST_CASE ("The Loudness Panel's bars read to a screen reader as the whole reading")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    host.processor.playing = loud (-12.0, -10.0, -16.0);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.reading().shortTerm, -12.0); }));
    juce::Component* bars = nullptr;
    for (auto* child : panel.getChildren())
        if (child->getName() == "Loudness")
            bars = child;
    REQUIRE (bars != nullptr);
    auto* handler = bars->getAccessibilityHandler();
    REQUIRE (handler != nullptr);
    CHECK (handler->getRole() == juce::AccessibilityRole::image);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString().contains ("Short-term " + minus + "12.0 LUFS"));
}

TEST_CASE ("The Loudness Panel colours at the 1 LU lines: on a line is within, just past it is not; silence is text3")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    // No Target yet.
    CHECK (panel.colourOf (-std::numeric_limits<double>::infinity()) == colour::text3);
    CHECK (panel.colourOf (-20.0) == colour::text1);

    host.processor.targetLufs = -14.0;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.target(), -14.0); }));
    // Exactly on either line is within.
    CHECK (panel.colourOf (-13.0) == colour::meter3);
    CHECK (panel.colourOf (-15.0) == colour::meter3);
    // Just past the upper line is past, just past the lower line is out.
    CHECK (panel.colourOf (-12.999) == colour::meterClip);
    CHECK (panel.colourOf (-15.001) == colour::meter1);
    CHECK (panel.colourOf (-std::numeric_limits<double>::infinity()) == colour::text3);
}

TEST_CASE ("The Loudness Panel scale with no Target and past its ends: fixed for any choice, clamped, silence and NaN at 0")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    auto& panel = editor.standing;
    // No Target: fixed whatever the choice.
    panel.setScale (LoudnessPanel::Scale::plus18);
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-36.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (0.0, 1.0e-9));
    CHECK (panel.scaleText() == "Strm +18");
    editor.lying.setScale (LoudnessPanel::Scale::plus18);
    CHECK (editor.lying.scaleText() == "+18");
    // Past the ends: clamped; outside the range: at the end; silence and NaN: 0.
    CHECK_THAT (panel.position (-18.0), WithinAbs (0.5, 1.0e-9));
    CHECK_THAT (panel.position (-36.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (-40.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (0.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (panel.position (5.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (panel.position (-std::numeric_limits<double>::infinity()), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (std::numeric_limits<double>::quiet_NaN()), WithinAbs (0.0, 1.0e-9));

    host.processor.targetLufs = -14.0;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.target(), -14.0); }));
    panel.setScale (LoudnessPanel::Scale::plus9);
    // -32..-5 round the Target.
    CHECK_THAT (panel.position (-5.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (panel.position (-4.0), WithinAbs (1.0, 1.0e-9));
    CHECK_THAT (panel.position (-32.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (-33.0), WithinAbs (0.0, 1.0e-9));
}
