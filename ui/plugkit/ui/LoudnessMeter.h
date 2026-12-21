#pragma once

// New in plugkit, for limiter1 (its loudness meter, beside the Gain Reduction and Output meters): one bar of
// Short-term loudness with Momentary over it and the Target marked, its number above it, the rest of the reading in
// its tooltip.

#include "EditorTick.h"
#include "LoudnessSource.h"
#include "MeterNumber.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace plugkit::ui
{

// The Loudness Meter: a bar of Short-term loudness on a scale of bottomLufs to topLufs, Momentary drawn over it
// lighter where it is louder, the Target as a tick across the rail, and Short-term's number above the bar ("−14.2", or
// "−inf" for silence) in place of a scale, as the suite's meters show theirs. Its tooltip gives the whole reading:
// Momentary, Short-term, Integrated, Loudness Range and true peak. Clicking it, or Space or Return while it has
// keyboard focus, restarts Integrated loudness, Loudness Range and true peak. A screen reader reads it as a button
// titled "Loudness Meter", its value the whole reading, pressed to restart. Read on the editor's tick, repainted only
// when what it draws changes: not on silence.
class LoudnessMeter final : public juce::Component, public juce::SettableTooltipClient, private EditorTick::Client
{
public:
    static constexpr double bottomLufs = -36.0, topLufs = 0.0;

    explicit LoudnessMeter (LoudnessSource& source);
    ~LoudnessMeter() override;

    // Where a loudness sits on the scale: 0 at bottomLufs and below (and silence), 1 at topLufs and above.
    static double position (double lufs);

    // The reading shown, as last read.
    const loudness::Reading& shownReading() const { return shown; }
    // The whole reading as words: the tooltip and what a screen reader says.
    static juce::String describe (const loudness::Reading& reading, bool clickToRestart = true);
    // Short-term's number, as drawn above the bar.
    static juce::String numberText (double lufs);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;

    static constexpr int numberHeight = meterNumberHeight;

private:
    void tick (double seconds) override;
    bool isActive() const override { return moving; }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void restart();
    juce::Rectangle<float> barArea() const;

    LoudnessSource& source;
    loudness::Reading shown;
    double target = -std::numeric_limits<double>::infinity();
    bool moving = false; // the last tick changed what is drawn
};

} // namespace plugkit::ui
