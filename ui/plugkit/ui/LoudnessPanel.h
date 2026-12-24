#pragma once

#include "EditorTick.h"
#include "LoudnessSource.h"
#include "display/DisplayFades.h"
#include "staple/controls/IconButton.h"

#include <functional>
#include <optional>

namespace plugkit::ui
{

// The measurement belongs to the processor. This view never edits Gain.
// Integrated covers the current pass, the graph the last 30 measured seconds.
class LoudnessPanel final : public juce::Component, private EditorTick::Client
{
public:
    explicit LoudnessPanel (LoudnessSource&);
    ~LoudnessPanel() override;

    LoudnessSource& loudnessSource() { return source; }
    const loudness::Reading& reading() const { return latest; }
    double shownLufs() const { return latest.integrated; }
    juce::String numberText() const;
    juce::String differenceText() const;

    // The owner supplies the Target selector and its numeric Custom editor.
    // A drag previews locally until release, then commits one undoable change.
    // Share the tab row when the host has room. Isolated studies keep their own header.
    static constexpr int targetWidth = 232;
    void setTargetHeaderHeight (int height);
    void setTargetChip (juce::Component*);
    void setAccessory (juce::Component*);
    std::function<bool()> customTarget;
    std::function<void (double)> onTargetDrag;
    double target() const { return dragValue.value_or (targetLufs); }

    void setShowMomentary (bool);
    bool showsMomentary() const { return momentary; }
    std::function<void (bool)> onMomentaryChanged;

    enum class Monitor { none, settling, unity, delta, both, bypass };
    void setMonitor (Monitor mode);
    Monitor getMonitor() const { return monitor; }
    bool monitoring() const { return monitor != Monitor::none; }

    double bottomLufs() const;
    double topLufs() const;
    double position (double lufs) const;
    juce::Rectangle<int> numberArea() const { return numberBox; }
    juce::Rectangle<int> barsArea() const { return plot; }
    staple::IconButton& pauseButton() { return pause; }
    staple::IconButton& restartButton() { return restart; }

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void visibilityChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class Bars;
    void tick (double) override;
    bool isActive() const override { return moving; }
    void followPause();
    void updateHelp();
    double differenceLu() const;
    void paintHistory (juce::Graphics&);
    float yAt (double lufs) const;
    bool nearTarget (juce::Point<float>) const;
    void cancelDrag();

    LoudnessSource& source;
    loudness::Reading latest;
    Monitor monitor = Monitor::none;
    double targetLufs = loudness::silence;
    std::optional<double> dragValue;
    juce::Point<float> pointer { -1, -1 };
    int headerHeight = 0;
    bool moving = false, custom = false, momentary = false, paused = false;
    std::unique_ptr<Bars> bars;
    staple::IconButton pause { "Pause", staple::Icon::pause }, restart { "Restart", staple::Icon::restart };
    juce::Component::SafePointer<juce::Component> targetChip, accessory;
    juce::Rectangle<int> numberBox, comparison, plot, timeBox, statistics;
    display::DisplayFades fades { { .top = 4.0f, .bottom = 12.0f, .left = 16.0f, .right = 0.0f } };
};

} // namespace plugkit::ui
