#pragma once

// limiter1's display (the spec's "Level display"): plugkit's Peak History Graph filling the display, as eq1's and gate1's
// graphs do, in its combined layout (one waveform of the louder channel, the Gain Reduction hanging from the top with its
// tags, the Short-term loudness as an orange line), with one Ceiling Line across it to drag the Ceiling, and a gain reduction readout.
// In a plugin shell, monitoring and history controls live in the footer.

// Unity and Delta are the processor's, in no Preset, A/B side or undo step (PluginProcessor::setUnity, setDelta).

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/LevelHistory.h"
#include "plugkit/ui/PeakHistoryGraph.h"
#include "plugkit/ui/FooterSelector.h"
#include "plugkit/ui/staple/controls/PillButton.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace plugkit::ui
{
class PluginFooter;

class LimiterDisplay final : public juce::Component, private plugkit::ui::EditorTick::Client
{
public:
    // The editor owns the graph and its history, and supplies monitoring state independently of presets.
    struct Monitor
    {
        std::function<bool()> unityOn, deltaOn, mono;
        std::function<void (bool)> setUnity, setDelta;
    };
    LimiterDisplay (PeakHistoryGraph& graph, juce::RangedAudioParameter& ceilingDb, Monitor monitor);
    ~LimiterDisplay() override;

    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    // The State Light's word: the Gain Reduction shown now, in dB, or "Clear".
    void setGainReduction (double db);
    juce::String stateText() const { return state; }
    static juce::String stateTextFor (double gainReductionDb);

    plugkit::ui::PeakHistoryGraph& graph() { return peaks; }
    plugkit::ui::CeilingLine& ceilingLine() { return ceiling; }
    staple::PillButton& unityButton() { return unity; }
    staple::PillButton& deltaButton() { return delta; }
    void attachFooter (PluginFooter&, staple::PillButton& loudness);
    // Display speed: Fast, Medium, Slow or Off, the editor's own choice.
    FooterSelector& speedSelector() { return speed; }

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

    Monitor monitor;
    PeakHistoryGraph& peaks;
    plugkit::ui::CeilingLine ceiling;
    staple::PillButton unity { "Unity" }, delta { "Delta", staple::tokens::colour::dynRange };
    FooterSelector speed;
    juce::String state;
    bool limiting = false;
};

} // namespace plugkit::ui
