// New in plugkit: the Loudness Panel (LoudnessPanel.h) against a test source standing in for a plugin's processor over a
// loudness::Tap: its scale round the Target, the number and its colour, the reading and scale chips, pause and restart,
// the plugin's Target chip in its slot, and where it lays things out standing and lying.

#include "TestProcessor.h"
#include "plugkit/test/EditorHarness.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LoudnessPanel.h"
#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/Help.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/controls/TextChip.h"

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
        lyingTarget.setChevron (true);
        lying.setTargetChip (&lyingTarget);
        lying.setAccessory (&lyingMatch);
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
    staple::TextChip lyingTarget { juce::String::fromUTF8 ("\xe2\x88\x92" "23 (Bcast)"), staple::TextChip::Look::filled };
    juce::TextButton lyingMatch { "Match" };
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
    // Its labels whole LU, so "−5" fits the standing scale.
    CHECK (LoudnessPanel::scaleLabelText (-5.0) == juce::String::fromUTF8 ("\xe2\x88\x92") + "5");
    CHECK (LoudnessPanel::scaleLabelText (-32.0) == juce::String::fromUTF8 ("\xe2\x88\x92") + "32");
    CHECK (LoudnessPanel::scaleLabelText (4.0) == "4");
    CHECK (LoudnessPanel::scaleLabelText (0.0) == "0");
    panel.setScale (LoudnessPanel::Scale::plus18);
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-41.0, 1.0e-9));
    CHECK_THAT (panel.topLufs(), WithinAbs (4.0, 1.0e-9));
    CHECK (panel.scaleChip().getButtonText() == "Strm +18");
    // Wider than the room beside pause and restart ("Strm +18" in the 104 px column), it takes a row of its own over
    // them and shows whole, not "Strm ...".
    REQUIRE (panel.scaleChip().getIdealWidth() > panel.getWidth() - panel.restartButton().getRight());
    CHECK (panel.scaleChip().getWidth() >= panel.scaleChip().getIdealWidth());
    CHECK (panel.scaleChip().getBottom() <= panel.restartButton().getY());
    CHECK (panel.scaleChip().getY() >= panel.barsArea().getBottom());
    CHECK (panel.scaleChip().getX() >= 0);
    CHECK (panel.scaleChip().getRight() <= panel.getWidth());
    panel.setScale (LoudnessPanel::Scale::absolute);
    CHECK_THAT (panel.bottomLufs(), WithinAbs (-36.0, 1.0e-9));
    CHECK (panel.scaleText() == "Abs");
    CHECK (editorOf (host).lying.scaleText() == "+9");
}

TEST_CASE ("Loudness choices keep full menu names, short faces and separate callbacks")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).standing;
    int readings = 0, scales = 0;
    panel.onShownChosen = [&] (auto) { ++readings; };
    panel.onScaleChosen = [&] (auto) { ++scales; };
    auto& scale = panel.scaleChip();
    REQUIRE (scale.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
    CHECK (scale.getButtonText() == "Strm +18");
    CHECK (scale.getAccessibilityHandler()->getValueInterface()->getCurrentValueAsString() == "Target +18");
    CHECK (panel.shown() == LoudnessPanel::Shown::shortTerm);
    CHECK (scales == 1);
    CHECK (readings == 0);
    panel.readingChip().pick (2);
    CHECK (panel.shown() == LoudnessPanel::Shown::integrated);
    CHECK (panel.scale() == LoudnessPanel::Scale::plus18);
    CHECK (readings == 1);
    panel.setScale (LoudnessPanel::Scale::absolute);
    CHECK (scales == 1);
    CHECK (scale.getButtonText() == "Abs");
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
    // The bars start 6 px under the bars' top, so the top scale label centred on it is drawn whole.
    CHECK (s.getY() >= static_cast<float> (standing.barsArea().getY()) + 6.0f);
    CHECK (m.getX() > s.getRight());
    CHECK (i.getX() > m.getRight());

    auto& lying = editor.lying;
    CHECK (lying.numberArea().getX() >= lying.barsArea().getRight());
    const auto ls = lying.barArea (LoudnessPanel::Shown::shortTerm), lm = lying.barArea (LoudnessPanel::Shown::momentary);
    CHECK (lm.getY() > ls.getBottom());
    CHECK (ls.getWidth() > 100.0f);
}

TEST_CASE ("The Loudness Panel lying gives its reading, Target and scale chips their whole width, and its scale's end label its room")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    auto& lying = editor.lying;
    host.settle();
    // None cut short ("Short ..." and "S..." in limiter1's Compact view, at 150 px for the lot).
    CHECK (lying.readingChip().getWidth() >= lying.readingChip().getIdealWidth());
    CHECK (editor.lyingTarget.getWidth() >= editor.lyingTarget.getIdealWidth());
    CHECK (lying.scaleChip().getWidth() >= lying.scaleChip().getIdealWidth());
    // Left to right, apart, and inside the panel.
    CHECK (lying.restartButton().getRight() <= editor.lyingTarget.getX());
    CHECK (editor.lyingTarget.getRight() <= lying.scaleChip().getX());
    CHECK (lying.scaleChip().getRight() <= lying.getWidth());
    CHECK (lying.readingChip().getRight() <= lying.getWidth());
    CHECK (lying.numberArea().getX() >= lying.barsArea().getRight());
    // The bars stop short of the bars' right edge, so the top label centred on their end is drawn whole.
    CHECK (lying.barArea (LoudnessPanel::Shown::shortTerm).getRight() + 10.0f <= static_cast<float> (lying.barsArea().getRight()));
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

TEST_CASE ("Loudness shows the proposed Gain and advances measured time on a steady signal")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).lying;
    panel.setSize (700, 180);
    host.processor.playing = loud (-18.0, -18.0, -18.0);
    REQUIRE (host.settleUntil ([&] { return panel.reading().seconds == 20.0; }));
    host.processor.playing.seconds = 21.0;
    REQUIRE (host.settleUntil ([&] { return panel.reading().seconds == 21.0; }));
    panel.setMatchPlan (plugkit::ui::planMatch (-14, -18, 2));
    CHECK (panel.matchPreview().contains ("18.0 LUFS"));
    CHECK (panel.matchPreview().contains ("+6.0 dB"));
    CHECK (panel.barsArea().getBottom() <= panel.pauseButton().getY());
    CHECK_FALSE (panel.numberArea().intersects (panel.barsArea()));
    panel.setMatchPlan ({ plugkit::ui::MatchPlan::State::monitoring });
    CHECK_FALSE (panel.matchPreview().contains ("Gain"));
    CHECK (panel.matchPreview() == "Play audio to resume");
}

TEST_CASE ("Loudness keeps the Match preview and controls clear of the meters in Compact")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& editor = editorOf (host);
    auto& panel = editor.lying;
    panel.setMatchPlan (plugkit::ui::planMatch (-14, -18, 2));
    for (int width : { 468, 528, 564 })
    {
        CAPTURE (width);
        panel.setSize (width, 300);
        panel.setShown (LoudnessPanel::Shown::integrated);
        CHECK (panel.matchPreview().contains ("Max short term"));
        CHECK (panel.matchPreview().contains ("+6.0 dB"));
        CHECK (panel.barsArea().getBottom() + 30 <= panel.pauseButton().getY());
        CHECK (panel.scaleChip().getRight() + 44 <= editor.lyingTarget.getX());
        CHECK (editor.lyingTarget.getRight() <= editor.lyingMatch.getX());
        CHECK (editor.lyingMatch.getRight() <= panel.getWidth());
        CHECK (panel.readingChip().getRight() <= panel.barsArea().getX());
        CHECK (panel.readingChip().getWidth() >= panel.readingChip().getIdealWidth());
        CHECK (panel.barArea (LoudnessPanel::Shown::shortTerm).getWidth() > 150.0f);
    }
}

TEST_CASE ("Loudness prints the selected value once and keeps both other values beside the bars")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).lying;
    host.processor.playing = loud (-12, -13, -14);
    REQUIRE (host.settleUntil ([&] { return juce::exactlyEqual (panel.reading().shortTerm, -12.0); }));
    using Shown = LoudnessPanel::Shown;
    const auto readings = { Shown::shortTerm, Shown::momentary, Shown::integrated };
    for (int width : { 520, 800 })
    {
        panel.setSize (width, 300);
        for (auto selected : readings)
        {
            panel.setShown (selected);
            const auto image = panel.createComponentSnapshot (panel.getLocalBounds());
            for (auto row : readings)
            {
                const auto bar = panel.barArea (row);
                const int centre = juce::roundToInt (bar.getCentreY());
                bool hasInk = false;
                for (int y = centre - 8; y < centre + 8; ++y)
                    for (int x = juce::roundToInt (bar.getRight()) + 12; x < panel.barsArea().getRight(); ++x)
                        hasInk |= image.getPixelAt (x, y).getAlpha() > 0;
                CHECK (hasInk == (row != selected));
            }
        }
    }
}

TEST_CASE ("Loudness distinguishes a manual pause from every monitoring hold while readings stay still")
{
    juce::ScopedJuceInitialiser_GUI juce;
    Host host;
    auto& panel = editorOf (host).lying;
    using Mode = LoudnessPanel::Monitor;
    using State = plugkit::ui::MatchPlan::State;
    host.processor.paused = true;
    REQUIRE (host.settleUntil ([&] { return panel.pauseButton().getTitle() == "Resume"; }));
    CHECK (panel.matchPreview() == "Resume to measure");
    panel.setMatchPlan (plugkit::ui::planMatch (-14, -18, 2));
    CHECK (panel.matchPreview().contains ("+6.0 dB"));
    panel.setMatchPlan ({ State::monitoring });
    CHECK (panel.pauseButton().getTitle() == "Measurement held");
    for (int width : { 520, 700 })
    {
        panel.setSize (width, 300);
        panel.setMonitor (Mode::unity);
        CHECK (panel.matchPreview() == "Turn off Unity to match");
        panel.setMonitor (Mode::both);
        CHECK (panel.matchPreview() == "Turn off Unity and Delta to match");
        CHECK (staple::helpTextOf (editorOf (host).lyingTarget).contains (panel.matchPreview()));
        CHECK_FALSE (panel.pauseButton().isEnabled());
        panel.setMonitor (Mode::delta);
        CHECK (panel.matchPreview() == "Turn off Delta to match");
        panel.setMonitor (Mode::bypass);
        CHECK (panel.matchPreview() == "Enable limiter to match");
        panel.setMonitor (Mode::settling);
        CHECK (panel.matchPreview() == "Play audio to resume");
    }
    panel.setMatchPlan ({ State::noReading });
    CHECK (panel.pauseButton().getTitle() == "Resume");
    CHECK (panel.pauseButton().isEnabled());
    CHECK (panel.matchPreview() == "Resume to measure");
    CHECK (staple::helpTextOf (editorOf (host).lyingTarget).contains ("Resume"));
    host.processor.paused = false;
    REQUIRE (host.settleUntil ([&] { return panel.pauseButton().getTitle() == "Pause"; }));
    CHECK (panel.matchPreview() == "Play 3 seconds to match");
}


TEST_CASE ("Loudness keeps the Match basis and the gain limit visible in short windows")
{
    juce::ScopedJuceInitialiser_GUI gui;
    Host host;
    auto& editor = editorOf (host);
    auto& panel = editor.lying;
    panel.setMatchPlan (plugkit::ui::planMatch (-14, -62, 2));
    for (int width : { 468, 520, 669, 719, 720, 800 })
    {
        CAPTURE (width);
        panel.setSize (width, 144);
        REQUIRE (panel.matchPreview().contains ("Max short term"));
        CHECK (panel.matchPreview().contains ("+24.0 dB (limit)"));
        const int space = width < 720 ? width - panel.barsArea().getX()
                                      : editor.lyingTarget.getX() - panel.scaleChip().getRight() - 60;
        CHECK (staple::textWidth (staple::readoutLabelFont(), panel.matchPreview()) <= space);
        CHECK (panel.readingChip().getBottom() <= panel.pauseButton().getY());
    }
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
