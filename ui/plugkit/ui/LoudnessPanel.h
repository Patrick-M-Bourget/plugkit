#pragma once

#include "staple/Tokens.h"

// New in plugkit, for limiter1 (Pat, 2026-12-13: "let's get closer to these layouts/features", FabFilter Pro-L 2's
// loudness meter): the whole Loudness Meter as Pro-L 2 lays it out, standing at the right of a Full view or lying along
// the bottom of a Compact one.

#include "EditorTick.h"
#include "LoudnessSource.h"
#include "LoudnessMatch.h"
#include "staple/controls/IconButton.h"
#include "staple/controls/ChoiceChip.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace plugkit::ui
{

// The Loudness Panel: Short-term, Momentary and Integrated loudness as three bars (S wide, M and I narrow) on a scale
// with the Target marked across them, the chosen reading as a big number coloured against the Target, and its controls:
//
// - the reading chip under the number ("Short Term", "Momentary", "Integrated"), which picks the number's reading;
// - pause (Pro-L 2's), which holds every reading where it stands until pressed again, and restart, which starts
//   Integrated, Loudness Range and true peak again;
// - the scale chip ("+9", or "Strm +9" with the Target's short name), which lays the scale round the Target, 18 LU under
//   it to 9 over ("+9") or 27 under to 18 over ("+18"), or fixed at −36 to 0 LUFS ("Abs"), as with no Target;
// - a slot for the plugin's Target chip (limiter1's ChoiceChip on its Target parameter, "−14 (Strm)") and one for an
//   accessory (limiter1's Match), which the plugin owns and the panel lays out.
//
// Standing, top to bottom: the number, the reading chip, the bars with the scale at their left and S M I under them,
// then a row of pause, restart and the scale chip, and the Target chip under it. Lying: the scale along the top, the
// bars one under another (S, M, I named at their left), and the number, chip, buttons and Target chip at the right.
//
// The number is text1 with no Target; with one, meter1 more than 1 LU under it, meter3 within 1 LU, meterClip more than
// 1 LU over. The bars take the same colours. A screen reader reads the bars as an image whose value is the whole reading
// (LoudnessMeter::describe). Read on the editor's tick, repainted only when what it draws changes.
class LoudnessPanel final : public juce::Component, private EditorTick::Client
{
public:
    enum class Orientation
    {
        standing,
        lying,
    };
    // The reading the number shows.
    enum class Shown
    {
        shortTerm,
        momentary,
        integrated,
    };
    // The scale: round the Target, or fixed.
    enum class Scale
    {
        plus9,
        plus18,
        absolute,
    };

    struct Config
    {
        Orientation orientation = Orientation::standing;
        // The Target's short name for the scale chip ("Strm"), or none.
        std::function<juce::String()> targetShortName;
    };

    LoudnessPanel (LoudnessSource& source, Config config);
    ~LoudnessPanel() override;

    // The plugin's Target chip and accessory, laid out by the panel and owned by the plugin; nullptr for none.
    void setTargetChip (juce::Component* chip);
    void setAccessory (juce::Component* accessory);
    // With a plan supplied the accessory is Match. Share enablement and help
    // between the production editor and the isolated meter study.
    void setMatchPlan (MatchPlan plan);
    void matchApplied();
    // The same Match lock can outlast a listening switch until audio runs again.
    enum class Monitor { settling, unity, delta, both, bypass };
    void setMonitor (Monitor mode);
    bool monitoring() const { return proposal.state == MatchPlan::State::monitoring; }
    juce::String matchPreview() const;

    Shown shown() const { return shownReading; }
    void setShown (Shown reading);
    Scale scale() const { return scaleMode; }
    void setScale (Scale mode);
    // Called on a pick from the reading chip or the scale chip, so the plugin can keep the choice with its session.
    std::function<void (Shown)> onShownChosen;
    std::function<void (Scale)> onScaleChosen;

    const loudness::Reading& reading() const { return latest; }
    double target() const { return targetLufs; }
    // The number's reading and its text ("−14.2", "−inf").
    double shownLufs() const;
    juce::String numberText() const;
    // The number's colour against the Target.
    juce::Colour colourOf (double lufs) const;
    // The scale's bottom and top in LUFS, as it stands.
    double bottomLufs() const;
    double topLufs() const;
    // Where a loudness sits on the scale: 0 at its bottom (and silence), 1 at its top.
    double position (double lufs) const;

    static juce::String shownName (Shown reading);
    juce::String scaleText() const;
    // A label on the bars' scale: whole LU with a true minus ("−5", "0", "4").
    static juce::String scaleLabelText (double lufs);

    juce::Rectangle<int> numberArea() const { return numberBox; }
    juce::Rectangle<int> barsArea() const;
    juce::Rectangle<float> barArea (Shown reading) const;
    staple::ChoiceChip& readingChip();
    staple::ChoiceChip& scaleChip();
    staple::IconButton& pauseButton() { return pause; }
    staple::IconButton& restartButton() { return restart; }

    // The big number's size, and the panel's width standing (the meter column's) and height lying.
    static constexpr float numberSize = staple::tokens::size::loudnessValue;
    static constexpr int standingWidth = 104, lyingHeight = 76;

    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    class Bars;

    void tick (double seconds) override;
    bool isActive() const override { return moving; }
    bool lying() const { return settings.orientation == Orientation::lying; }
    juce::String scaleText (Scale mode) const;
    void follow();
    void followPause();
    void updateMatchControls();
    Monitor monitor = Monitor::settling;
    bool spacious() const { return lying() && getWidth() >= 468 && getHeight() >= 144; }
    // Place the proposal above the controls when its text would compete with Target.
    bool wrapProposal() const { return spacious() && getWidth() < 720; }
    void paintSummary (juce::Graphics&) const;
    bool matchLinked = false, awaitingPass = false;
    MatchPlan proposal { MatchPlan::State::noReading };

    LoudnessSource& source;
    const Config settings;
    loudness::Reading latest;
    double targetLufs = -std::numeric_limits<double>::infinity();
    Shown shownReading = Shown::shortTerm;
    Scale scaleMode = Scale::plus9;
    bool moving = false;

    std::unique_ptr<Bars> bars;
    std::unique_ptr<staple::ChoiceChip> readingButton, scaleButton;
    staple::IconButton pause { "Pause", staple::Icon::pause }, restart { "Restart", staple::Icon::restart };
    juce::Component* targetChip = nullptr;
    juce::Component* accessory = nullptr;
    juce::Rectangle<int> numberBox;
};

} // namespace plugkit::ui
