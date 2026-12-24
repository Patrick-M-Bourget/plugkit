#pragma once

#include "plugkit/ui/AnalyzerSettings.h"
#include "plugkit/ui/staple/controls/CyclingRow.h"
#include "plugkit/ui/FooterPopoverFrame.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{


class PluginFooter;

// Summarize the enabled spectrum sources, including the external sidechain.
juce::String analyzerButtonText (const AnalyzerSettings& settings);

// Analyzer Tilt after a click on its row: the next of Off, 3, 4.5 and 6 dB/oct above tilt, wrapping
// from 6 to Off.
double nextAnalyzerTilt (double tilt);

// One labelled trigger sized for every source combination.
class AnalyzerButton final : public FooterReadout
{
public:
    AnalyzerButton();
    bool updateSources (const AnalyzerSettings&); // True when the footer needs layout.

    int getIdealWidth() const;
};

// The Analyzer popover the footer's Analyzer button opens: Pre, Post
// and Sidechain as a segmented group, the Range, Resolution, Speed and Analyzer Tilt rows, then Peak
// Hold. Every change goes to the supplied writer, never to the undo history; while open
// it follows settings restored with the session on the editor's tick (EditorTick).
class AnalyzerPopover final : public FooterPopoverFrame
{
public:
    using Read = std::function<AnalyzerSettings()>;
    using Write = std::function<void (AnalyzerSettings)>;
    AnalyzerPopover (Read read, Write write);
    ~AnalyzerPopover() override;

    // The footer owns layout. Keep the button alive for the lifetime of the popover.
    void attachTo (PluginFooter&, AnalyzerButton&);

    // After one of its controls changes a setting.
    std::function<void()> onSettingsChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class SourceButton;
    class PeakHoldButton;
    class TiltRow;

    // Shows the settings the processor holds.
    void followProcessor() override;
    void store();
    juce::Rectangle<int> sourcesArea() const;

    Read readSettings;
    Write writeSettings;
    std::unique_ptr<SourceButton> showPreEq, showPostEq, showSidechain;
    staple::CyclingRow range, resolution, speed;
    std::unique_ptr<TiltRow> tilt;
    std::unique_ptr<PeakHoldButton> peakHold;
};

} // namespace plugkit::ui
