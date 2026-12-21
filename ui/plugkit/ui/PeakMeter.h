#pragma once

// New in plugkit, for limiter1 (Pat, 2026-12-13: closer to FabFilter Pro-L 2's meters): a peak meter of any of a level
// history's levels, standing or lying, rising from the bottom or hanging from the top, with its held peak as a number.

#include "EditorTick.h"
#include "LevelHistory.h"
#include "MeterNumber.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace plugkit::ui
{

// A Peak Meter: one bar per reading, side by side (stacked when lying), each the reading's level as a meter shows it
// (ShownLevel: rising at once, falling at 20 dB/s), with a held-peak tick on it that holds 1 s then falls the same way.
//
// - level: the bars rise from lowDb at the bottom (the left, lying) to highDb in the meters' gradient, fixed to the scale
//   as the Output Meter's is (meter2 from −16 dB, meter3 from −6, meterClip from 0).
// - reduction: the bars hang from the top (the right, lying) in the suite's gain-reduction red, 0 dB there to lowDb's
//   depth, as Pro-L 2's gain-reduction bars run against its level bars.
//
// Its number is the highest peak since it was last reset ("−0.8", "−inf"; a reduction's as its depth, "2.4"): above the
// bars standing, at their right end lying, in the place a held true-peak number sits on Pro-L 2. Clicking it, or Space or
// Return while it has keyboard focus, resets the number and the ticks. An optional scale labels the bars every
// scaleStepDb (along the top, lying; at the left, standing). A screen reader reads it as a button by its name, its value
// the bars' levels and the held peak, pressed to reset. Read on the editor's tick, repainted only while it moves.
class PeakMeter final : public juce::Component, public juce::SettableTooltipClient, private EditorTick::Client
{
public:
    enum class Orientation
    {
        standing,
        lying,
    };
    enum class Kind
    {
        level,
        reduction,
    };
    struct Config
    {
        Orientation orientation = Orientation::standing;
        Kind kind = Kind::level;
        // A level's scale, lowDb at the bottom (left) to highDb; a reduction's, 0 at the top (right) to lowDb's depth.
        double lowDb = -60.0, highDb = 6.0;
        bool showsNumber = true;
        // Labels every scaleStepDb, or none at 0.
        double scaleStepDb = 0.0;
        // What a label reads over its level: K-14's 14, so -14 dBFS reads 0.
        double labelOffsetDb = 0.0;
        // A bar's thickness, and the gap between bars.
        float barThickness = 6.0f, barGap = 3.0f;
        // The bars' names, as a screen reader reads their levels ("Left", "Right"); none for one bar.
        juce::StringArray barNames;
        // The held number's colour for a held level; text1, or meterClip above 0 dB, unless given (limiter1's is meter1,
        // green, while the held peak stays under the Ceiling).
        std::function<juce::Colour (double heldDb)> numberColour;
        bool showUnit = false;
        juce::String rowLabel;
        // A non-consuming snapshot taken once on the editor tick, before both views read it.
        std::function<double (int channel)> peakDb;
        std::function<bool()> truePeak;
    };

    PeakMeter (std::vector<std::unique_ptr<LevelReading>> readings, const juce::String& name, Config config);

    PeakMeter (const juce::String& name, Config config) : PeakMeter ({}, name, std::move (config)) {}

    // A bar per member of Record, from history; a level's floor is its lowDb, a reduction's 0.
    template <typename Record>
    PeakMeter (LevelHistory<Record>& history, std::vector<double Record::*> members, const juce::String& name, Config config)
        : PeakMeter (readingsOf (history, members, config), name, config)
    {
    }
    ~PeakMeter() override;

    // Use the same ceiling tolerance on standing and horizontal limiters.
    static juce::Colour ceilingColour (double heldDb, double ceilingDb);

    const Config& config() const { return settings; }

    // A level meter's scale, picked by its owner (plugkit#396, after Pro-L 2's meter scale menu; limiter1's lying meters
    // in Compact). loudness asks the owner to show loudness in place of the peaks (its LoudnessPanel's); the meter only
    // reports it. Give the meter the widest scale's lowDb at construction: its bars rest there.
    struct Scale
    {
        juce::String name;
        double lowDb, highDb, stepDb, labelOffsetDb = 0.0;
        bool loudness = false;
    };
    // -48, -32 and -16 dB, K-14 (0 at -14 dBFS) and Loudness.
    static std::vector<Scale> standardScales();
    static juce::StringArray scaleNames (const std::vector<Scale>& scales);
    // Sets a level meter's scale: its range, its labels' step and offset (a reduction meter ignores it).
    void setScale (const Scale& scale);
    int bars() const { return static_cast<int> (shown.size()); }
    // A bar's level as shown, and its held-peak tick.
    double shownDb (int bar) const { return shown[static_cast<size_t> (bar)]; }
    double tickDb (int bar) const { return ticks[static_cast<size_t> (bar)]; }
    // The highest peak since the last reset, over all its bars: the number.
    double heldDb() const { return held; }
    juce::String numberText() const;
    void reset();
    juce::String unit() const;
    void shareResetWith (PeakMeter& other) { other.resetSerial = resetSerial; }

    // How far along the scale a level reaches: 0 at lowDb (a reduction's 0 dB) to 1 at highDb (a reduction's lowDb).
    double position (double db) const;
    // Where the bars run, and each bar's band across that.
    juce::Rectangle<float> barsArea() const;
    juce::Rectangle<float> barArea (int bar) const;
    // The number's box, and the scale's.
    juce::Rectangle<float> numberArea() const;
    juce::Rectangle<float> scaleArea() const;

    // The number's width lying, room for "−inf".
    static constexpr float lyingNumberWidth = 36.0f, scaleHeight = 12.0f, scaleWidth = 22.0f;
    static constexpr double holdSeconds = 1.0;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    template <typename Record>
    static std::vector<std::unique_ptr<LevelReading>> readingsOf (LevelHistory<Record>& history, const std::vector<double Record::*>& members, const Config& config)
    {
        std::vector<std::unique_ptr<LevelReading>> readings;
        for (const auto member : members)
            readings.push_back (std::make_unique<ShownLevel<Record>> (history, member, config.kind == Kind::level ? plugkit::levelFloorDb : 0.0,
                                                                      std::numeric_limits<double>::infinity(), false));
        return readings;
    }

    void tick (double seconds) override;
    bool isActive() const override { return moving; }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    juce::String describe() const;
    bool lying() const { return settings.orientation == Orientation::lying; }
    bool reduction() const { return settings.kind == Kind::reduction; }
    // A zoom changes only the bar scale. Never latch the bottom of a previous scale as a peak.
    double rest() const { return reduction() ? 0.0 : plugkit::levelFloorDb; }

    std::vector<std::unique_ptr<LevelReading>> readings;
    Config settings;
    std::vector<double> shown, ticks, tickHeldFor;
    void clearHold();
    std::shared_ptr<unsigned> resetSerial = std::make_shared<unsigned> (0);
    unsigned lastReset = 0;
    bool readsTruePeak = false;
    double held;
    bool moving = false;
};

} // namespace plugkit::ui
