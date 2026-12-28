#pragma once

// New in plugkit, for limiter1: the Peak History Graph, the last five seconds of a limiter's peaks with what it took off
// them, and the Ceiling Line laid over it to set the limiter's ceiling. Modelled on LevelGraph: it reads any record type's
// members from a plugin's level history, moves on audio time and repaints only when records arrive.
//
// Mirrored (the layout it starts in): the left channel draws in the top half and the right in the bottom half, mirrored, 0 dBFS towards the outer edge and
// quieter towards the middle. Each half shows the output peak as a soft amber fill with a clear edge, and the part the
// limiter removed (from the output peak out to the peak before the limiter) in the suite's gain-reduction red. Delta mode
// shows only the removed part. Grid lines at 0, -12 and -24 dB, dB labels at the right, L and R at the left, and seconds
// along the bottom.
//
// Combined (Pat, 2026-12-13: FabFilter Pro-L 2's display, "one combined waveform"): one plot of the louder channel, rising
// from the bottom, 0 dBFS near the top: the output peak in the same amber, the peak before the limiter as a faint fill
// behind it, and gain reduction descending from zero at the top. When the source provides actual reduction,
// the trace and its single largest visible reading use that stream, independently of input and output levels.
// Other sources can estimate removal from the peak difference and optionally show a loudness line.

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/GlobalBypassFade.h"
#include "plugkit/ui/display/CachedGradientFill.h"
#include "plugkit/ui/display/DisplayFades.h"
#include "plugkit/ui/KeyboardSlider.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/display/GridLayer.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace plugkit::ui
{

class PeakHistoryGraph final : public juce::Component, private EditorTick::Client
{
public:
    // Reads each record's left and right output peaks and left and right peaks before the limiter, in dBFS. A mono
    // plugin can point the right members at the left ones, or call setMono, to show its one channel in both halves.
    template <typename Record>
    PeakHistoryGraph (LevelHistory<Record>& history,
                      double Record::* leftOutputDb,
                      double Record::* rightOutputDb,
                      double Record::* leftInputDb,
                      double Record::* rightInputDb,
                      const juce::AudioProcessor& audioProcessor,
                      const std::atomic<float>& globalBypass,
                      double Record::* gainReductionDb = nullptr)
        : PeakHistoryGraph (audioProcessor, globalBypass)
    {
        feed = std::make_unique<Feed<Record>> (*this, history, Members<Record> { leftOutputDb, rightOutputDb, leftInputDb, rightInputDb, gainReductionDb });
    }
    ~PeakHistoryGraph() override;

    PeakHistoryGraph (const PeakHistoryGraph&) = delete;
    PeakHistoryGraph& operator= (const PeakHistoryGraph&) = delete;

    // Five seconds across at the medium speed (the default); each half from topDb at its outer edge to bottomDb at the middle.
    static constexpr double spanSeconds = 5.0, topDb = 3.0, bottomDb = -30.0;
    static constexpr double reductionSpanDb = 12.0;

    // How fast it scrolls (plugkit#395, after Pro-L 2's display speeds): fast shows the last fastSpan seconds, medium
    // spanSeconds (as it always has), slow slowSpan; off holds the picture still and takes no records until it moves
    // again. Opt-in: a graph that never calls setSpeed is medium. The editor keeps the choice, not a parameter.
    enum class Speed
    {
        fast,
        medium,
        slow,
        off,
    };
    static constexpr double fastSpan = 2.5, slowSpan = 10.0;
    void setSpeed (Speed speed);
    Speed speed() const { return shownSpeed; }
    // The seconds across the plot at the current speed (off keeps the span it froze at).
    double span() const { return spanNow; }
    static juce::StringArray speedNames() { return { "Fast", "Medium", "Slow", "Off" }; }
    static constexpr double fastestSampleRate = 768000.0;
    // The margins around the plot: L and R at the left, the dB labels at the right, the seconds along the bottom.
    static constexpr float labelsLeft = 18.0f, labelsRight = 30.0f, labelsBottom = 18.0f;
    // The plot has no box (Pat, 2026-12-13: smooth faded borders, never a rectangular outline): its grid, fills and
    // edges dissolve into the window at its edges, most at the oldest end, and only a little at the top, the bottom
    // and now, so the peaks near 0 dB and the newest stay clear. The labels round it stay crisp.
    static constexpr display::EdgeFades edgeFades { .top = 16.0f, .bottom = 32.0f, .left = 56.0f, .right = 12.0f };

    enum class Half
    {
        left,  // the top half
        right, // the bottom half
    };

    enum class Layout
    {
        mirrored,
        combined,
    };
    void setLayout (Layout layout);
    Layout layout() const { return shownLayout; }

    // The loudness line: called as records arrive, the loudness (LUFS) to draw for them, or not finite for none; empty
    // to draw none. Combined only.
    void setLoudnessLine (std::function<double()> loudnessNow);
    bool hasLoudnessLine() const { return static_cast<bool> (loudnessNow); }

    // A tag on the deepest reduction of a half-second: how far back it is, and how much the limiter took off.
    struct ReductionTag
    {
        int runsAgo;
        double db;
    };
    static constexpr double tagSeconds = 0.5, tagLeastDb = 0.3;
    // Candidate peaks, newest first. The measured GR trace captions just the deepest visible one.
    std::vector<ReductionTag> reductionTags() const;
    static juce::String tagText (double db);
    // The loudness drawn runsAgo back, or not finite for none.
    double loudnessAgo (int runsAgo) const;

    // The plot inside a graph of these bounds, and where a level draws in it: the same for the Ceiling Line laid over it.
    static juce::Rectangle<float> plotIn (juce::Rectangle<float> bounds);
    static float yOf (double db, juce::Rectangle<float> plot, Half half);
    // Where a level draws in the combined plot: from bottomDb at its bottom to topDb at its top.
    static float yOfCombined (double db, juce::Rectangle<float> plot);
    juce::Rectangle<float> plot() const { return plotIn (getLocalBounds().toFloat()); }

    // Delta: only what the limiter removed, without the output peaks.
    void setDelta (bool shouldShowDelta);
    bool delta() const { return deltaOn; }
    // Mono: the left members in both halves.
    void setMono (bool shouldShowMono);
    bool mono() const { return monoOn; }

    struct Peaks
    {
        double leftOutputDb = bottomDb, rightOutputDb = bottomDb, leftInputDb = bottomDb, rightInputDb = bottomDb;
        // A negative value means the source has no measured reduction. Zero is a real measurement.
        double gainReductionDb = -1.0;
    };
    // What the column secondsAgo from the right edge draws: the loudest of the records it covers.
    Peaks drawnAt (double secondsAgo) const;

    std::uint64_t recordsTaken() const { return taken; }
    int recordsHeld() const { return held; }
    Peaks peaksAgo (int runsAgo) const;

    // Point at a measured column to inspect the hit as it travels through the history.
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String inspectionText() const;
    juce::String valueText() const;

    float globalBypassFade() const { return bypassFade.value(); }
    float removedAlpha() const;

    void paint (juce::Graphics& g) override;

private:
    struct Held
    {
        float leftOutputDb, rightOutputDb, leftInputDb, rightInputDb;
        float loudness = std::numeric_limits<float>::quiet_NaN();
        float gainReductionDb = -1.0f;
    };

    template <typename Record>
    struct Members
    {
        double Record::* leftOutputDb;
        double Record::* rightOutputDb;
        double Record::* leftInputDb;
        double Record::* rightInputDb;
        double Record::* gainReductionDb;
    };

    struct FeedBase
    {
        virtual ~FeedBase() = default;
    };
    template <typename Record>
    struct Feed final : FeedBase, LevelHistory<Record>::Subscriber
    {
        Feed (PeakHistoryGraph& g, LevelHistory<Record>& h, Members<Record> m) : graph (g), history (h), members (m)
        {
            history.subscribe (*this);
        }
        ~Feed() override { history.unsubscribe (*this); }
        Feed (const Feed&) = delete;
        Feed& operator= (const Feed&) = delete;

        void levelsRead (std::span<const Record> records) override
        {
            if (graph.shownSpeed == Speed::off)
                return;
            graph.sizeFor (graph.sampleRate());
            const float loudness = graph.loudnessNow ? static_cast<float> (graph.loudnessNow()) : std::numeric_limits<float>::quiet_NaN();
            for (const auto& record : records)
                graph.take ({ static_cast<float> (record.*members.leftOutputDb),
                              static_cast<float> (record.*members.rightOutputDb),
                              static_cast<float> (record.*members.leftInputDb),
                              static_cast<float> (record.*members.rightInputDb),
                              loudness,
                              members.gainReductionDb ? static_cast<float> (record.*members.gainReductionDb) : -1.0f });
            graph.taken += records.size();
            graph.repaint();
        }

        PeakHistoryGraph& graph;
        LevelHistory<Record>& history;
        Members<Record> members;
    };

    PeakHistoryGraph (const juce::AudioProcessor& audioProcessor, const std::atomic<float>& globalBypass);

    void take (const Held& peaks);
    void tick (double seconds) override;
    bool isActive() const override { return isShowing() && bypassFade.isMoving(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    double sampleRate() const;
    double spanRecords() const;
    void sizeFor (double rate);
    Peaks column (int index, int columns, double floorDb = bottomDb) const;
    struct Inspection
    {
        std::uint64_t record;
        double peakDb, reductionDb;
    };
    std::optional<Inspection> inspection;
    void paintInspection (juce::Graphics&, juce::Rectangle<float>) const;
    const Held& heldAgo (int runsAgo) const;
    void paintHalf (juce::Graphics& g, juce::Rectangle<float> plotArea, Half half, int columns, int width) const;
    void paintCombined (juce::Graphics& g, juce::Rectangle<float> plotArea, int columns, int width);
    float xOfRunsAgo (int runsAgo, juce::Rectangle<float> plotArea) const;

    const juce::AudioProcessor& processor;
    std::vector<Held> peaks; // a ring of the newest records, newest at newest
    int newest = -1, held = 0;
    std::uint64_t taken = 0;
    bool deltaOn = false, monoOn = false;
    Layout shownLayout = Layout::mirrored;
    Speed shownSpeed = Speed::medium;
    double spanNow = spanSeconds;
    std::function<double()> loudnessNow;
    GlobalBypassFade bypassFade;
    display::DisplayFades fades { edgeFades };
    display::CachedLabels labels;
    display::CachedGradientFill outputFill;
    std::unique_ptr<FeedBase> feed; // last: it goes first, so nothing is handed records once the rest is going
};

class PeakMeter;

// The Ceiling Line: the limiter's ceiling across both halves of a Peak History Graph, laid over the graph (at its bounds,
// or taller with setGraphTop, so the readout pill has room above). Dragged up or down on its handle or on either line, it
// sets the parameter in one undo step, a quarter as fast with Shift. Double-click returns the default.
// In combined mode, drag the readout like a knob, or click it or press Return to type.
class CeilingLine : public KeyboardSlider
{
public:
    explicit CeilingLine (juce::RangedAudioParameter& ceiling);
    ~CeilingLine() override;

    // Where the graph starts, down from this line's top; the graph's bounds are this line's below it.
    void setGraphTop (float y);
    // One line across a combined graph (PeakHistoryGraph::Layout::combined), up louder, rather than one in each half.
    void setCombined (bool combined);
    bool combined() const { return combinedOn; }
    void setTruePeak (bool enabled);
    void showLine (bool visible) { lineVisible = visible; repaint(); }
    juce::String displayedValue() const;
    bool keyPressed (const juce::KeyPress&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::Rectangle<float> plot() const;

    // Where the line draws in each half, or nothing while the ceiling is under the graph's scale.
    std::optional<float> lineY (PeakHistoryGraph::Half half) const;
    juce::Point<float> handleCentre() const;
    juce::Rectangle<float> pillBounds() const;
    void placeOnMeter (PeakMeter&, juce::Rectangle<int> graph, juce::Rectangle<int> readout);
    juce::Point<float> meterHandleCentre() const;
    bool isLit() const;

    static juce::String pillText (double db);
    static constexpr float grabDistance = 5.0f, handleInset = 64.0f, handleRadius = 7.0f, hitRadius = 11.0f;
    static constexpr float pillHeight = 20.0f, pillGap = 6.0f;

    void paint (juce::Graphics& g) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent&) override {}

private:
    double valueDraggedBy (double from, float pixels, bool fine) override;

    void beginEntry();
    void finishEntry (bool apply);
    juce::Component::SafePointer<PeakMeter> output;
    juce::Rectangle<float> meterReadout;
    int graphWidth = 0;
    bool draggingMeter = false;
    float labelWidth() const { return meterReadout.isEmpty() ? 58.0f : 42.0f; }
    bool onMeterHandle (juce::Point<float>) const;
    juce::String unit() const;
    juce::String valueWithUnit (double db) const;
    std::optional<bool> truePeak;
    std::unique_ptr<juce::TextEditor> field;
    juce::String initialText;
    bool readoutPressed = false, invalidEntry = false;
    float graphTop = 0.0f;
    bool lineVisible = true;
    bool combinedOn = false;
    bool draggingRight = false; // a drag on the bottom half's line: down is louder there
    juce::SliderParameterAttachment attachment;
};

} // namespace plugkit::ui
