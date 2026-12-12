#pragma once

// New in plugkit, lifted from comp1's plugin/GainReductionMeter.h (comp1 at 754016a), in namespace plugkit::ui: it
// shows any LevelReading, named by the plugin, where comp1's picks one of its three stages' readings.

#include "EditorTick.h"
#include "LevelHistory.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace plugkit::ui
{

// One stage's Gain Reduction, as one bar hanging from the top of a rail, in the kit's dynRange to dynRangeInner
// gradient, on a fixed scale of 0 to scaleDb, labelled every 6 dB. A plugin makes one per stage, from one of its
// level records' Gain Reductions (in dB, 0 and up), named for the stage: comp1's are "Gate Gain Reduction", "Gain
// Reduction" and "Limiter Gain Reduction". Each tick it shows the most Gain Reduction read since the last, rising at
// once and falling at 20 dB/s (LevelBallistics), and repaints only while it moves: not on silence. A screen reader
// finds it as a read-only element titled with its name, read with its value ("6.0 dB"), the true one over scaleDb too;
// it is no stop for Tab, and takes no mouse input. Named, titled and tooltipped alike, as a test finds it.
class GainReductionMeter final : public juce::Component, public juce::SettableTooltipClient, private EditorTick::Client
{
public:
    // Shows reading, a Gain Reduction in dB, as name.
    GainReductionMeter (std::unique_ptr<LevelReading> reading, const juce::String& name);

    // Shows the Gain Reduction in Record's gainReductionDb, from history, as name.
    template <typename Record>
    GainReductionMeter (LevelHistory<Record>& history, double Record::* gainReductionDb, const juce::String& name)
        : GainReductionMeter (std::make_unique<ShownLevel<Record>> (history, gainReductionDb, 0.0), name)
    {
    }

    // The Gain Reduction shown, in dB: 0 and up.
    double shownDb() const { return shown; }
    // Where a Gain Reduction reaches down the scale: 0 at the top, 1 at scaleDb and over.
    static double position (double db);

    void paint (juce::Graphics& g) override;

    static constexpr double scaleDb = 24.0, labelStepDb = 6.0;
    static constexpr int labelHeight = 12, barInset = 6;

private:
    void tick (double seconds) override;
    bool isActive() const override { return shown > 0.0; }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    // Where the bar runs, from 0 dB at its top to scaleDb at its bottom.
    juce::Rectangle<float> barArea() const;

    std::unique_ptr<LevelReading> reading; // the stage's Gain Reduction
    double shown = 0.0;
};

} // namespace plugkit::ui
