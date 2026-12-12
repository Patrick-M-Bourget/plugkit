#pragma once

// New in plugkit, lifted from comp1's plugin/TransferCurveGraph.h (comp1 at 754016a): in namespace plugkit::ui, the
// plugin passing in what comp1's read from its processor (the curve its Engine plays, read each tick, the Detection
// Level, as a LevelReading or a level history's record member, Global Bypass's raw value, and the settings text, made
// from the curve drawn), so it names nothing of the plugin's own; a Detection Level is held on its scale, as comp1's
// level history held it.

#include "EditorTick.h"
#include "GlobalBypassFade.h"
#include "LevelHistory.h"
#include "display/GridLayer.h"
#include "plugkit/TransferCurve.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace plugkit::ui
{

// A compressor's Transfer Curve Graph: the Transfer Curve its Engine plays, as output level over input level, with the
// Detection Level as a dot moving along it. comp1's Transfer Curve inset draws one.
//
// Both axes run from scaleDb (-60 dB) to 0 dB: input (the Detection Level) left to right, output bottom to top. The
// curve is output = input less the Transfer Curve's Gain Reduction there (dynamics::gainReduction, the Engine's own
// function), from the curve the plugin says its Engine plays (playedCurve, read each tick), which may differ from the
// stored settings (comp1's can play a Threshold and Ratio of its own), so Host Automation of what isn't played isn't
// drawn. The dot sits on the curve at the Detection Level (a LevelReading, on the graph's scale): each tick the
// loudest read since the last, rising at once and falling at 20 dB/s (LevelBallistics), as a Detection Level ring
// shows it; above 0 dB at the right edge, and not drawn at or under the bottom of the scale. Made from a level
// history, it takes every record of it for its whole life, shown or not.
//
// It follows the plugin on the editor's tick, so whatever changes the curve (an edit, Host Automation, undo, an A/B
// switch, a restored session) shows, and repaints only when the curve's settings change, the dot moves or the Global
// Bypass fade moves.
//
// Under Global Bypass the curve and the dot, which show the compressor's work, dim to a share of their alphas
// (GlobalBypassFade), gliding on the tick, so they read as not applied; the grid and labels stay.
//
// Drawn with stock Staple tokens on plugkit-ui's grid layer, thinned to fit an inset: a line every 20 dB on both axes,
// the 0 dB ones the zero lines, with dB labels; the curve as Staple's main curve (its outer halo, its halo, then its
// line) and the dot filled in anSc. It paints no background and no fades: it sits on whatever the plugin puts behind
// it. It is no stop for Tab and takes no mouse input: what holds it (comp1's inset, which hides it from the screen
// reader) is the control, and reads settingsText(). Named "Transfer Curve".
class TransferCurveGraph final : public juce::Component, private EditorTick::Client
{
public:
    // The settings it draws, as a screen reader reads them, from the curve it draws: comp1's reads Threshold and Ratio
    // as their knobs read them and Knee to one decimal, "Threshold −18.00 dB, Ratio 4:1, Knee 6.0 dB".
    using SettingsText = std::function<juce::String (const dynamics::Curve&)>;

    // Draws playedCurve, read each tick, with detectionLevel, a Detection Level in dB, as the dot (held on the scale:
    // over 0 dB at 0 dB, at or under -scaleDb not drawn); dims under globalBypass, the Global Bypass parameter's raw
    // value (GlobalBypassFade), which must outlive the graph; reads its settings as settingsText says.
    TransferCurveGraph (std::function<dynamics::Curve()> playedCurve,
                        std::unique_ptr<LevelReading> detectionLevel,
                        const std::atomic<float>& globalBypass,
                        SettingsText settingsText);

    // The same, the dot the Detection Level in Record's detectionLevelDb, from history, on the graph's scale.
    template <typename Record>
    TransferCurveGraph (std::function<dynamics::Curve()> playedCurve,
                        LevelHistory<Record>& history,
                        double Record::* detectionLevelDb,
                        const std::atomic<float>& globalBypass,
                        SettingsText settingsText)
        : TransferCurveGraph (std::move (playedCurve),
                              std::make_unique<ShownLevel<Record>> (history, detectionLevelDb, -scaleDb, 0.0),
                              globalBypass,
                              std::move (settingsText))
    {
    }

    static constexpr double scaleDb = 60.0, gridStepDb = 20.0;

    // The Transfer Curve's settings it draws from.
    const dynamics::Curve& curve() const { return drawn; }
    // The output level in dB it draws at an input level in dB.
    double outputAt (double inputDb) const { return inputDb - dynamics::gainReduction (inputDb, drawn); }
    // The Detection Level its dot shows, in dB, -scaleDb to 0; none while the dot isn't drawn.
    std::optional<double> dotDb() const;
    // Where the dot is drawn, in dB: x the Detection Level, y the curve's output there; none while it isn't drawn.
    std::optional<juce::Point<double>> dot() const;
    // Where an input and output level in dB are drawn, from its top left.
    juce::Point<float> pointAt (double inputDb, double outputDb) const;

    // How far into Global Bypass it shows, 0 to 1 (GlobalBypassFade).
    float globalBypassFade() const { return bypassFade.value(); }
    // The curve's and the dot's alpha: 1, dimmed as the fade goes to 1.
    float curveAlpha() const { return bypassFade.dim (1.0f); }

    // The settings it draws, as a screen reader reads them (SettingsText, of curve()).
    juce::String settingsText() const { return spoken (drawn); }

    void paint (juce::Graphics& g) override;

private:
    void tick (double seconds) override;
    bool isActive() const override { return shown > -scaleDb || bypassFade.isMoving(); }

    std::function<dynamics::Curve()> played;
    std::unique_ptr<LevelReading> level; // the Detection Level, on the graph's scale
    SettingsText spoken;
    dynamics::Curve drawn;
    double shown = -scaleDb;
    GlobalBypassFade bypassFade;
    display::CachedLabels labels;
};

} // namespace plugkit::ui
