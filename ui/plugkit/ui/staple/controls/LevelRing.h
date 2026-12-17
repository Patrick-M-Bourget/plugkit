#pragma once

// Moved from comp1's plugin/LevelRing.h (comp1 at fb13add), in namespace staple, its level read through a callable in
// place of comp1's LevelHistory and its readings left to the plugin.

#include "../../EditorTick.h"
#include "Knob.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace staple
{

// A level in a knob's ring: the knob's lane, outside its face, filled on a parameter's scale, so the level reads
// against the value the knob shows. Each tick it asks for the level to show (rising at once and falling at 20 dB/s, as
// plugkit::ui::LevelBallistics shows one) and repaints only while it moves. It is display only: a press or drag on the
// lane does nothing, it is no stop for Tab, and its tooltip lines are empty (design-system/components/Knob).
// It joins the editor's tick as its knob does, so it is made before its knob is put under the editor.
class LevelRing final : public Knob::RingHandler, private plugkit::ui::EditorTick::Client
{
public:
    // What a ring shows.
    struct Reading
    {
        // Where the fill starts: the bottom of the range, filling up to the level; or its top, filling down by the
        // level in dB, as a Gain Reduction meter hangs from its top.
        bool fromTop;
        juce::Colour colour;
    };

    // The level to show, in dB, seconds after the last tick: from the bottom of scale's range up for a level, from 0
    // up for a reduction. Held within floorOf and ceilingOf.
    using Level = std::function<double (double seconds)>;
    // The lowest level a ring shows, which shows nothing: the bottom of scale's range, or 0 for a reduction.
    static double floorOf (const juce::RangedAudioParameter& scale, Reading reading);
    // The highest level a ring shows: the top of scale's range, or its span for a reduction.
    static double ceilingOf (const juce::RangedAudioParameter& scale, Reading reading);

    // Where a level in dB lands on the knob's sweep, 0 to 1.
    using Placement = std::function<double (double db)>;
    // A level on scale's range placed around a Threshold on the knob's sweep: from the bottom of the range up to
    // thresholdDb() over the sweep up to the knob's value, and from thresholdDb() up to the range's top over the rest,
    // each in proportion to dB. So the fill passes the knob's pointer exactly while the level is over the Threshold.
    static Placement aroundThreshold (Knob& knob, const juce::RangedAudioParameter& scale, std::function<double()> thresholdDb);

    // The level placed on scale's own sweep unless placement is given.
    LevelRing (Knob& knob, const juce::RangedAudioParameter& scale, Level level, Reading reading, Placement placement = {});

    // The level the lane is filled with, in dB.
    double shownDb() const { return shown; }
    // Where on the knob's sweep the fill starts, 0 to 1: 0 from the bottom, under 1 from the top.
    double filledFrom() const;
    // Where on the knob's sweep the fill ends, 0 to 1.
    double filledTo() const;

    bool isInteractive() const override { return false; }
    void paintRing (juce::Graphics& g, Knob& knob, juce::Point<float> centre, float inner, float outer) override;

private:
    void tick (double seconds) override;
    bool isActive() const override { return shown > floor; }

    Knob& knob;
    const juce::RangedAudioParameter& scale;
    const Level level;
    const Reading reading;
    const Placement placement;
    const double floor;
    double shown;
    // Where the fill last ended: a Placement that moves (aroundThreshold's) repaints the ring on a steady level.
    double shownTo = 0.0;
};

} // namespace staple
