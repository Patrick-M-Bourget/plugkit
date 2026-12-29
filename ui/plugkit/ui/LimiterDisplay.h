#pragma once

// limiter1's display (the spec's "Level display"): plugkit's Peak History Graph filling the display, as eq1's and gate1's
// graphs do, in its combined layout. The louder channel rises from the bottom, gain reduction hangs from the top.
// Drag the Ceiling line or edit its readout below the output meter.
// In a plugin shell, monitoring and history controls live in the footer.

// Unity and Delta are the processor's, in no Preset, A/B side or undo step (PluginProcessor::setUnity, setDelta).

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/FooterReadout.h"
#include "VuMeter.h"
#include "PeakMeter.h"
#include "staple/controls/SegmentedSwitch.h"
#include "FooterPopoverFrame.h"
#include "staple/controls/IconButton.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace plugkit::ui
{
class PluginFooter;
class LoudnessPanel;

class LimiterDisplay final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    // The editor owns the graph and its history, and supplies monitoring state independently of presets.
    struct Monitor
    {
        std::function<bool()> unityOn, deltaOn, mono;
        std::function<void (bool)> setUnity, setDelta;
    };
    LimiterDisplay (PeakHistoryGraph& graph, juce::RangedAudioParameter& ceilingDb, Monitor monitor, LoudnessPanel* panel = nullptr);
    ~LimiterDisplay() override;

    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    // The State Light's word: the Gain Reduction shown now, in dB, or "Clear".
    void setGainReduction (double db);
    VuMeter& vuMeter() { return vu; }
    staple::SegmentedSwitch& views() { return tabs; }
    // Apply a saved tab without writing a preference back to its owner.
    void setView (int view);
    void showVu (bool enabled) { select (enabled ? 1 : 0); }
    void showLoudness (bool enabled) { select (enabled ? 2 : 0); }
    std::function<void (int)> onViewChanged;
    // Keep readings accessible on Level. Only a measurement hold needs visible status beside the tabs.
    void setLoudness (double shortTerm, double integrated, bool held, bool monitoring = false);
    juce::String stateText() const { return state; }
    static juce::String stateTextFor (double gainReductionDb);

    plugkit::ui::PeakHistoryGraph& graph() { return peaks; }
    plugkit::ui::CeilingLine& ceilingLine() { return ceiling; }
    OutputToggle& unityButton() { return unity; }
    staple::IconButton& deltaButton() { return delta; }
    void attachFooter (PluginFooter&, PeakMeter& output);
    FooterReadout& displayButton() { return preferences; }
    juce::PopupMenu displayMenu();
    void setOutputScale (int index);
    int outputScale() const { return rangeIndex; }
    void setHistorySpeed (PeakHistoryGraph::Speed);

    // The top bar's height, the gap under it and the room the Ceiling Line's pill takes over the graph.
    static constexpr int topBarTop = 10, topBarSide = 14, pillGap = 8;
    static constexpr int ceilingRoom = static_cast<int> (plugkit::ui::CeilingLine::pillHeight + plugkit::ui::CeilingLine::pillGap);
    // A Gain Reduction under this reads as Clear.
    static constexpr double clearBelowDb = 0.05;

private:
    // Follows the processor: Unity and Delta as a load or another editor left them, and mono.
    void tick (double seconds) override;
    void updateMonitorHelp();
    juce::Rectangle<int> topBar() const;
    juce::Rectangle<int> loudnessBounds() const;
    bool sharesTargetRow() const;
    void paintHold (juce::Graphics&) const;

    void select (int view);
    Monitor monitor;
    LoudnessPanel* programme;
    VuMeter vu;
    staple::SegmentedSwitch tabs;
    PeakHistoryGraph& peaks;
    plugkit::ui::CeilingLine ceiling;
    OutputToggle unity { "Unity", std::nullopt, "=" };
    staple::IconButton delta { "Delta", staple::Icon::delta };
    void updateHistoryHelp();
    FooterReadout preferences { "Display", "Display", "Set history speed in Level or zoom the OUT meter. K-14 puts zero at −14 dBFS." };
    juce::Component::SafePointer<PeakMeter> out;
    int rangeIndex = 0;
    juce::String state;
    bool limiting = false;
    juce::String holdText;
};

} // namespace plugkit::ui
