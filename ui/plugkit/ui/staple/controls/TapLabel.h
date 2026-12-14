#pragma once

// New in plugkit (plugkit#370, after FabFilter Timeless 3's DELAY label, which taps the tempo): a knob's name line that
// is also its Tap button.

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace staple
{

// A knob's name (paintKnobName's look) that turns into TAP while the pointer is over it, with a row of dotCount small
// dots under it. Each click is a tap: it lights the next dot, and from the second tap on reports the time between taps,
// averaged over the last maxIntervals, through onTapped. A pause longer than timeoutSeconds starts a new count and
// clears the dots. Disabled for tapping (setTapEnabled, as a plugin does while Sync is on), it is the plain name and
// takes no presses. With focus, Space taps. A screen reader reads it as a button named "Tap <name>".
//
// It goes where the knob's name goes: on a Wheel's name line (Wheel::setNameComponent), or a plugin's own.
class TapLabel final : public juce::Component, private juce::Timer
{
public:
    explicit TapLabel (const juce::String& name);
    ~TapLabel() override;

    juce::String nameText() const { return name; }
    void setNameText (const juce::String& text);
    void setTapEnabled (bool enabled);
    bool isTapEnabled() const { return tapEnabled; }
    void setAccent (juce::Colour colour);

    // Seconds between the last taps, averaged; called from the second tap of a run.
    std::function<void (double secondsBetweenTaps)> onTapped;

    // A tap at this time in seconds (a click uses the clock's): what a click does, for tests.
    void tapAt (double seconds);
    // The taps in the current run, and how many dots are lit (the run's taps, wrapping round dotCount).
    int tapsInRun() const { return static_cast<int> (times.size()) + droppedTaps; }
    int litDots() const;
    // What it shows now: TAP while hovered and enabled, else the name.
    juce::String shownText() const;
    bool isShowingTap() const { return tapEnabled && (hovered || tapsInRun() > 0); }

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;
    void enablementChanged() override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    static constexpr int dotCount = 8, maxIntervals = 4;
    static constexpr double timeoutSeconds = 2.0;
    static constexpr float dotSize = 3.0f, dotGap = 4.0f;

private:
    void timerCallback() override;
    static double now();

    juce::String name;
    juce::Colour accent;
    bool tapEnabled = true, hovered = false;
    // The times of the run's last maxIntervals + 1 taps, and how many earlier taps of the run were let go.
    std::vector<double> times;
    int droppedTaps = 0;
};

} // namespace staple
