#pragma once

// New in plugkit, lifted from comp1's plugin/LevelGraph.h (comp1 at 754016a): in namespace plugkit::ui, reading any
// record type's Input Level, Output Level and Gain Reduction members from a plugin's level history, and Global Bypass's
// raw value, where comp1's reads its own LevelRecord and processor; levelsAgo gives what it holds, as comp1's recordAgo
// did.

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/GainReductionShading.h"
#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/display/CachedGradientFill.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/display/GridLayer.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace plugkit::ui
{

// The Level and Gain Reduction Graph: the Input Level, the Output Level and a dynamics stage's Gain Reduction over the
// last spanSeconds, the newest audio at the right edge, older audio moving left. It takes every record of the editor's
// level history (LevelHistory) for its whole life, shown or not, so a tab that shows it shows the recent past when it
// is chosen again; it moves on audio time, as records arrive, and holds still (and repaints nothing) when they stop.
// Its span is spanSeconds at any width, a record being plugkit::runSamples at the processor's sample rate (or the
// assumed one); each pixel column shows the loudest Input and Output Level and the most Gain Reduction of the records
// it covers, so a one-run transient is never lost between columns.
//
// One dB scale: 0 dB at the top to scaleDb down at the bottom. The levels are dBFS, anything under the scale (the
// floor too) at the bottom; Gain Reduction hangs from the top, r dB of it reaching r dB down. Drawn with stock Staple
// tokens on plugkit-ui's grid layer: a line every second from the right edge and every 10 dB, the 0 dB one the zero
// line, with dB labels at the right; the Input Level as an an-fill area under an an-line trace, the Output Level as a
// curve-main line, and the Gain Reduction as a dyn-range line filled up to the top in the Gain Reduction meter's
// gradient; the edges dissolve into the window's background over the design system's display fades (DisplayFades).
//
// Under Global Bypass the levels are the signal as it passes, so they stay; the Gain Reduction, which the stage would
// apply but doesn't, dims, its line and fill at a share of their alphas (GlobalBypassFade), gliding on the editor's
// tick, the only repaint it asks for with no records arriving.
//
// A screen reader finds it as a read-only image titled "Level and Gain Reduction Graph", read with the latest record's
// levels ("Input Level −12.0 dBFS, Output Level −12.0 dBFS, Gain Reduction 0.0 dB"); it is no stop for Tab and takes no
// mouse input. Named "Level", which a test finds it by.
class LevelGraph final : public juce::Component, private EditorTick::Client
{
public:
    // Shows each record of history from then on: its inputDb, outputDb and gainReductionDb members. Reads the sample
    // rate from audioProcessor and Global Bypass from globalBypass, the parameter's raw value; history, audioProcessor and
    // globalBypass must outlive the graph.
    template <typename Record>
    LevelGraph (LevelHistory<Record>& history,
                double Record::* inputDb,
                double Record::* outputDb,
                double Record::* gainReductionDb,
                const juce::AudioProcessor& audioProcessor,
                const std::atomic<float>& globalBypass)
        : LevelGraph (audioProcessor, globalBypass)
    {
        feed = std::make_unique<Feed<Record>> (*this, history, inputDb, outputDb, gainReductionDb);
    }
    ~LevelGraph() override;

    LevelGraph (const LevelGraph&) = delete;
    LevelGraph& operator= (const LevelGraph&) = delete;

    static constexpr double spanSeconds = 5.0, scaleDb = 60.0, gridStepDb = 10.0, gridStepSeconds = 1.0;
    // The fastest sample rate whose span the graph keeps whole: the history it holds is bounded.
    static constexpr double fastestSampleRate = 768000.0;

    // The levels of one record, or what one pixel column draws. Drawn on the scale: the loudest Input and Output
    // Level, in dBFS from -scaleDb (silence, and anything under the scale) to 0, and the most Gain Reduction, in dB
    // from 0 to scaleDb.
    struct Levels
    {
        double inputDb = -scaleDb, outputDb = -scaleDb, gainReductionDb = 0.0;
    };
    // What the column secondsAgo before the newest record (0 to spanSeconds) draws: the test model of the drawing.
    Levels drawnAt (double secondsAgo) const;
    // How long one pixel column covers: spanSeconds over the width.
    double columnSeconds() const;

    // How many records it has taken since it was made, and the levels of the one runsAgo before the newest (0, the
    // newest, to recordsHeld() - 1), as taken.
    std::uint64_t recordsTaken() const { return taken; }
    int recordsHeld() const { return held; }
    Levels levelsAgo (int runsAgo) const;

    // The text a screen reader reads as its value.
    juce::String valueText() const;

    // How far into Global Bypass it shows, 0 to 1 (GlobalBypassFade).
    float globalBypassFade() const { return bypassFade.value(); }
    // The Gain Reduction's fill's alpha: gainReductionShadingAlpha, dimmed as the fade goes to 1.
    float gainReductionFillAlpha() const { return bypassFade.dim (gainReductionShadingAlpha); }
    // The Gain Reduction's line's alpha: 1, dimmed as the fade goes to 1.
    float gainReductionLineAlpha() const { return bypassFade.dim (1.0f); }

    void paint (juce::Graphics& g) override;

private:
    struct Held
    {
        float inputDb, outputDb, gainReductionDb;
    };

    // What subscribes it to a history of some record type, until it goes.
    struct FeedBase
    {
        virtual ~FeedBase() = default;
    };
    template <typename Record>
    struct Feed final : FeedBase, LevelHistory<Record>::Subscriber
    {
        Feed (LevelGraph& g, LevelHistory<Record>& h, double Record::* in, double Record::* out, double Record::* reduction)
            : graph (g), history (h), inputDb (in), outputDb (out), gainReductionDb (reduction)
        {
            history.subscribe (*this);
        }
        ~Feed() override { history.unsubscribe (*this); }
        Feed (const Feed&) = delete;
        Feed& operator= (const Feed&) = delete;

        void levelsRead (std::span<const Record> records) override
        {
            graph.sizeFor (graph.sampleRate());
            for (const auto& record : records)
                graph.take ({ static_cast<float> (record.*inputDb), static_cast<float> (record.*outputDb), static_cast<float> (record.*gainReductionDb) });
            graph.taken += records.size();
            graph.repaint();
        }

        LevelGraph& graph;
        LevelHistory<Record>& history;
        double Record::* inputDb;
        double Record::* outputDb;
        double Record::* gainReductionDb;
    };

    LevelGraph (const juce::AudioProcessor& audioProcessor, const std::atomic<float>& globalBypass);

    void take (const Held& levels);
    void tick (double seconds) override;
    bool isActive() const override { return isShowing() && bypassFade.isMoving(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    double sampleRate() const;
    // How many records the span covers, at the sample rate.
    double spanRecords() const;
    // Sizes the history for the sample rate: only when that needs more than it holds, keeping what it holds.
    void sizeFor (double rate);
    // Column (0 at the right edge) of a width-column graph, from the records it covers.
    Levels column (int index, int columns) const;
    const Held& heldAgo (int runsAgo) const;

    const juce::AudioProcessor& processor;
    std::vector<Held> levels; // a ring of the newest records, newest at newest
    int newest = -1, held = 0;
    std::uint64_t taken = 0;
    GlobalBypassFade bypassFade;
    display::CachedLabels labels;
    display::DisplayFades fades;
    // The Gain Reduction's and the Input Level's areas, filled from their gradients drawn once.
    display::CachedGradientFill reductionFill, inputFill;
    std::unique_ptr<FeedBase> feed; // last: it goes first, so nothing is handed records once the rest is going
};

} // namespace plugkit::ui
