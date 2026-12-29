#pragma once

// New in plugkit, lifted from comp1's plugin/GainReductionMeter.h (comp1 at 754016a), in namespace plugkit::ui: it
// shows any LevelReading, named by the plugin, where comp1's picks one of its three stages' readings. New in plugkit: the
// plugin sets the scale, so a gate's meter can reach as deep as its Gate Range.

#include "EditorTick.h"
#include "LevelHistory.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace plugkit::ui
{

// One stage's Gain Reduction, as one bar hanging from the top of a rail, in the kit's dynRange to dynRangeInner
// gradient, on a scale of 0 to scaleDb() that the plugin sets (24 dB unless it says otherwise), labelled every
// labelStepDb() (labelStepFor(): every 6 dB on the 24 dB scale). A plugin makes one per stage, from one of its
// level records' Gain Reductions (in dB, 0 and up), named for the stage: comp1's are "Gate Gain Reduction", "Gain
// Reduction" and "Limiter Gain Reduction". Each tick it shows the most Gain Reduction read since the last, rising at
// once and falling at 20 dB/s (LevelBallistics), and repaints only while it moves: not on silence. A screen reader
// finds it as a read-only element titled with its name, read with its value ("6.0 dB"), the true one over scaleDb() too;
// it is no stop for Tab, and takes no mouse input. A limiter shows the number above it instead of the scale
// (showNumberAbove). Named, titled and tooltipped alike, as a test finds it.
class GainReductionMeter final : public juce::Component, public juce::SettableTooltipClient, private EditorTick::Client
{
public:
    // The scale a meter has unless its plugin sets another: a compressor's.
    static constexpr double defaultScaleDb = 24.0;

    // Shows reading, a Gain Reduction in dB, as name, on a scale of 0 to scaleDb (more than 0).
    GainReductionMeter (std::unique_ptr<LevelReading> reading, const juce::String& name, double scaleDb = defaultScaleDb);

    // Shows the Gain Reduction in Record's gainReductionDb, from history, as name, on a scale of 0 to scaleDb.
    template <typename Record>
    GainReductionMeter (LevelHistory<Record>& history, double Record::* gainReductionDb, const juce::String& name, double scaleDb = defaultScaleDb)
        : GainReductionMeter (std::make_unique<ShownLevel<Record>> (history, gainReductionDb, 0.0), name, scaleDb)
    {
    }

    // The Gain Reduction shown, in dB: 0 and up.
    double shownDb() const { return shown; }
    // The Gain Reduction at the bar's bottom, in dB, and how far apart its labels are.
    double scaleDb() const { return scale; }
    double labelStepDb() const { return labelStep; }
    // Where a Gain Reduction reaches down the scale: 0 at the top, 1 at scaleDb() and over.
    double position (double db) const;

    // The labels' spacing on a scale of 0 to scaleDb: the finest of 1, 2, 3, 6, 12, 18, 24 and 30 dB (then 30 dB
    // more at a time) that splits it into 5 steps or fewer, so a 12 dB scale is labelled every 3 dB, 24 dB every 6,
    // 48 dB every 12 and 90 dB every 18.
    static double labelStepFor (double scaleDb);

    // Draws the Gain Reduction shown as a number above the bar ("2.4"; MeterNumber.h), with no scale, the bar centred
    // in the meter as the Loudness Meter's is: a limiter's meters, which read as numbers over plain bars. Off unless the
    // plugin turns it on, so a compressor's and a gate's meters keep their scale.
    void showNumberAbove (bool shown);
    bool showsNumberAbove() const { return numberAbove; }
    // The number drawn above the bar while showsNumberAbove(), the Gain Reduction shown now.
    juce::String numberText() const;

    void paint (juce::Graphics& g) override;

    static constexpr int labelHeight = 12, barInset = 6;
    // The bar's width with the number above it: the Loudness Meter's.
    static constexpr float numberBarWidth = 10.0f;

    // Where the bar runs, from 0 dB at its top to scaleDb() at its bottom.
    juce::Rectangle<float> barArea() const;

private:
    void tick (double seconds) override;
    bool isActive() const override { return shown > 0.0; }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    std::unique_ptr<LevelReading> reading; // the stage's Gain Reduction
    double scale = defaultScaleDb, labelStep = labelStepFor (defaultScaleDb);
    double shown = 0.0;
    bool numberAbove = false;
};

} // namespace plugkit::ui
