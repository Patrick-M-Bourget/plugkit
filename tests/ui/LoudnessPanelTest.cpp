#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/Help.h"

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
    GainState gain = GainState::unavailable;
    GainState loudnessGainState() const override { return gain; }
    bool changed = false;
    bool settingsChangedDuringPass() const override { return changed; }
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
          panel (p)
    {
        panel.customTarget = [this] { return custom; };
        panel.setTargetChip (&target);
        panel.setAccessory (&numeric);
        addAndMakeVisible (panel);
        setSize (800, 240);
    }
    plugkit::ui::EditorTick& editorTick() override { return tick; }
    void paint (juce::Graphics& g) override { g.fillAll (colour::bg0); }
    void resized() override { panel.setBounds (getLocalBounds()); }

    plugkit::ui::EditorTick tick;
    bool custom = false;
    juce::TextButton target { "Streaming -14 LUFS" }, numeric { "-14.0 LUFS" };
    LoudnessPanel panel;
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

TEST_CASE ("The Loudness Panel's pause holds the source, and its restart restarts it")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).panel;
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

TEST_CASE ("The Loudness Panel's bars read to a screen reader as the whole reading")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).panel;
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

TEST_CASE ("Loudness measures Integrated against the reference without changing a running pass")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& panel = editorOf (host).panel;
    CHECK (panel.differenceText() == "Waiting for audio");
    CHECK (panel.numberText() == juce::String::charToString (0x2014));
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-36.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (std::numeric_limits<double>::quiet_NaN()), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (-80.0), WithinAbs (0.0, 1.0e-9));
    CHECK_THAT (panel.position (5.0), WithinAbs (1.0, 1.0e-9));
    host.processor.playing = loud (-11, -10, -13.2);
    REQUIRE (host.settleUntil ([&] { return panel.numberText() == minus + "13.2"; }));
    CHECK (panel.differenceText().isEmpty());
    host.processor.targetLufs = -14;
    REQUIRE (host.settleUntil ([&] { return panel.differenceText() == "0.8 LU above"; }));
    const auto scale = panel.bottomLufs();
    host.processor.playing = loud (-30, -22, -16.4);
    REQUIRE (host.settleUntil ([&] { return panel.differenceText() == "2.4 LU below"; }));
    CHECK_THAT (panel.bottomLufs(), WithinAbs (scale, 1.0e-9));
    host.processor.targetLufs = -16.4;
    REQUIRE (host.settleUntil ([&] { return panel.differenceText() == "On target"; }));
    CHECK (host.processor.restarts == 0);
}

TEST_CASE ("Loudness separates target entry, history, measurement controls and Integrated at every size")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& editor = editorOf (host);
    auto& panel = editor.panel;
    for (int width : { 420, 520, 659, 660, 820 })
        for (bool custom : { false, true })
        {
            CAPTURE (width, custom);
            editor.custom = custom;
            panel.setSize (width, 184);
            REQUIRE (host.settleUntil ([&] { return editor.numeric.isVisible() == custom; }));
            const auto graph = panel.barsArea();
            CHECK (graph.getHeight() > 48);
            CHECK (graph.getWidth() > 300);
            CHECK_FALSE (graph.intersects (panel.numberArea()));
            CHECK_FALSE (graph.intersects (editor.target.getBounds()));
            CHECK_FALSE (panel.numberArea().intersects (editor.target.getBounds()));
            CHECK_FALSE (graph.intersects (panel.pauseButton().getBounds()));
            CHECK_FALSE (graph.intersects (panel.restartButton().getBounds()));
            if (custom)
            {
                CHECK (editor.numeric.getX() >= editor.target.getRight());
                CHECK (editor.numeric.getRight() <= width);
                CHECK_FALSE (graph.intersects (editor.numeric.getBounds()));
            }
        }
}

TEST_CASE ("Loudness target drag previews locally, commits once and respects cancellation")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& panel = editorOf (host).panel;
    int writes = 0;
    panel.onTargetDrag = [&] (double value) { host.processor.targetLufs = value; ++writes; };
    host.processor.targetLufs = -14;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.target(), -14.0); }));
    const auto graph = panel.barsArea().toFloat();
    const juce::Point<float> start { graph.getCentreX(), graph.getBottom() - graph.getHeight() * static_cast<float> (panel.position (-14)) };
    const auto end = start.translated (0.0f, -graph.getHeight() / 8.0f);
    const auto held = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    for (bool cancel : { true, false })
    {
        panel.mouseDown (harness::mouseEvent (panel, start, held, start));
        panel.mouseDrag (harness::mouseEvent (panel, end, held, start));
        CHECK (panel.target() > -14.0);
        CHECK (writes == 0);
        if (cancel) CHECK (panel.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
        panel.mouseUp (harness::mouseEvent (panel, end, {}, start));
        CHECK (writes == (cancel ? 0 : 1));
    }
    CHECK (host.processor.targetLufs > -14.0);
    CHECK (host.processor.restarts == 0);
}

TEST_CASE ("Loudness preserves manual pause through monitor holds")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& panel = editorOf (host).panel;
    using Mode = LoudnessPanel::Monitor;
    host.processor.paused = true;
    REQUIRE (host.settleUntil ([&] { return panel.pauseButton().getTitle() == "Resume"; }));
    CHECK (panel.pauseButton().getIcon() == staple::Icon::play);
    for (auto mode : { Mode::unity, Mode::delta, Mode::both, Mode::bypass, Mode::settling })
    {
        panel.setMonitor (mode);
        CHECK_FALSE (panel.pauseButton().isEnabled());
        CHECK (panel.pauseButton().getTitle() == "Measurement held");
        CHECK (staple::helpTextOf (panel.pauseButton()).contains ("held"));
    }
    panel.setMonitor (Mode::none);
    CHECK (panel.pauseButton().isEnabled());
    CHECK (panel.pauseButton().getTitle() == "Resume");
    host.processor.paused = false;
    REQUIRE (host.settleUntil ([&] { return panel.pauseButton().getTitle() == "Pause"; }));
    CHECK (panel.pauseButton().getIcon() == staple::Icon::pause);
}

TEST_CASE ("Loudness keeps time on a steady signal and the optional momentary trace independent of Integrated")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& panel = editorOf (host).panel;
    host.processor.playing = loud (-15, -8, -17);
    for (int i = 0; i < 200; ++i) host.processor.playing.history.push (-15, -8);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.reading().seconds, 20.0); }));
    host.processor.playing.seconds = 21.0;
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.reading().seconds, 21.0); }));
    const auto graph = panel.barsArea();
    const auto before = panel.createComponentSnapshot (graph);
    panel.setShowMomentary (true);
    const auto after = panel.createComponentSnapshot (graph);
    bool changed = false;
    for (int y = 0; y < graph.getHeight(); ++y)
        changed |= before.getPixelAt (graph.getWidth() / 2, y) != after.getPixelAt (graph.getWidth() / 2, y);
    CHECK (changed);
    CHECK (panel.numberText() == minus + "17.0");
    CHECK (host.processor.restarts == 0);
}


TEST_CASE ("Loudness help respects gain limits, display rounding and mixed passes")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& source = host.processor;
    auto& panel = editorOf (host).panel;
    using Gain = PanelProcessor::GainState;
    const auto shows = [&] (const juce::String& hint) {
        return host.settleUntil ([&] { return staple::helpTextOf (panel).contains (hint); });
    };
    source.targetLufs = -14;
    source.playing = loud (-18, -19, -12.1);
    source.gain = Gain::minimum;
    REQUIRE (shows ("Lower In"));
    source.gain = Gain::adjustable;
    REQUIRE (shows ("lowering Gain"));
    source.playing = loud (-12, -11, -15.5);
    REQUIRE (shows ("Raise Gain"));
    source.gain = Gain::maximum;
    REQUIRE (shows ("maximum"));
    source.gain = Gain::adjustable;
    source.playing.integrated = -13.96;
    REQUIRE (shows ("Integrated covers"));
    CHECK (panel.differenceText() == "On target");
    source.changed = true;
    REQUIRE (shows ("Restart"));
    CHECK (source.restarts == 0);
}


TEST_CASE ("Match plan edges: no target before no reading, the Gain range's ends, a float-equal Gain, and the help text")
{
    using State = plugkit::ui::MatchPlan::State;
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    const auto negInf = -std::numeric_limits<double>::infinity();
    // a) A non-finite target beats a non-finite reading; either alone gives its own state.
    CHECK (plugkit::ui::planMatch (nan, -18.0, 2.0) == (plugkit::ui::MatchPlan { State::noTarget }));
    CHECK (plugkit::ui::planMatch (nan, nan, 2.0) == (plugkit::ui::MatchPlan { State::noTarget }));
    CHECK (plugkit::ui::planMatch (-14.0, negInf, 2.0) == (plugkit::ui::MatchPlan { State::noReading }));
    // b) Ready, exactly at the top of the range, past it, past the bottom, and with a custom range.
    CHECK (plugkit::ui::planMatch (-14.0, -18.0, 2.0) == (plugkit::ui::MatchPlan { State::ready, -18.0, 6.0, false }));
    CHECK (plugkit::ui::planMatch (-14.0, -15.0, 23.0) == (plugkit::ui::MatchPlan { State::ready, -15.0, 24.0, false }));
    CHECK (plugkit::ui::planMatch (-14.0, -62.0, 2.0) == (plugkit::ui::MatchPlan { State::ready, -62.0, 24.0, true }));
    CHECK (plugkit::ui::planMatch (-14.0, -10.0, 2.0) == (plugkit::ui::MatchPlan { State::ready, -10.0, 0.0, true }));
    CHECK (plugkit::ui::planMatch (-14.0, -40.0, 2.0, -12.0, 12.0) == (plugkit::ui::MatchPlan { State::ready, -40.0, 12.0, true }));
    // c) Already there as floats, at the range's ends, and one float-equal Gain.
    CHECK (plugkit::ui::planMatch (-14.0, -62.0, 24.0) == (plugkit::ui::MatchPlan { State::atMaximum }));
    CHECK (plugkit::ui::planMatch (-14.0, -10.0, 0.0) == (plugkit::ui::MatchPlan { State::atMinimum }));
    CHECK (plugkit::ui::planMatch (-14.0, -14.0, 24.0) == (plugkit::ui::MatchPlan { State::aligned }));
    CHECK (plugkit::ui::planMatch (-14.0, -14.0000001, 6.0) == (plugkit::ui::MatchPlan { State::aligned }));
    const auto near = plugkit::ui::planMatch (-14.0, -14.001, 6.0);
    CHECK (near.state == State::ready);
    CHECK_THAT (near.gainDb, WithinAbs (6.001, 1.0e-9));
    // d) The help text.
    CHECK (plugkit::ui::matchHelp (plugkit::ui::planMatch (-14.0, -18.0, 2.0))
              == "Loudest short-term " + minus + "18.0 LUFS. Set Gain to +6.0 dB and restart measurement.");
    CHECK (plugkit::ui::matchHelp (plugkit::ui::planMatch (-14.0, -62.0, 2.0))
              == "Loudest short-term " + minus + "62.0 LUFS. Set Gain to +24.0 dB (limit) and restart measurement.");
    CHECK (plugkit::ui::matchHelp (plugkit::ui::planMatch (-14.0, -10.0, 2.0))
              == "Loudest short-term " + minus + "10.0 LUFS. Set Gain to 0.0 dB (limit) and restart measurement.");
    CHECK (plugkit::ui::matchHelp (plugkit::ui::MatchPlan { State::atMaximum })
              == "Gain is at its maximum. Check the input level.");
}
