#pragma once

#include "plugkit/ui/AnalyzerSettings.h"
#include "plugkit/ui/staple/controls/CyclingRow.h"
#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/staple/controls/Popover.h"
#include "plugkit/ui/staple/controls/TextChip.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace plugkit::ui
{


class PluginFooter;

// What the footer's Analyzer button reads: the sources it shows of Pre and Post, "Pre + Post", "Pre",
// "Post" or "Off".
juce::String analyzerButtonText (const AnalyzerSettings& settings);

// Analyzer Tilt after a click on its row: the next of Off, 3, 4.5 and 6 dB/oct above tilt, wrapping
// from 6 to Off.
double nextAnalyzerTilt (double tilt);

// The footer's Analyzer button: a filled chip 28 tall reading analyzerButtonText,
// with a down chevron, at least 92 px wide. A click opens and closes the Analyzer popover.
class AnalyzerButton final : public staple::TextChip
{
public:
    AnalyzerButton();

    int getIdealWidth() const;
};

// The Analyzer popover the footer's Analyzer button opens: Pre, Post
// and Sidechain as a segmented group, the Range, Resolution, Speed and Analyzer Tilt rows, then Peak
// Hold. Every change goes to the supplied writer, never to the undo history; while open
// it follows settings restored with the session on the editor's tick (EditorTick).
class AnalyzerPopover final : public staple::Popover, private EditorTick::Client
{
public:
    using Read = std::function<AnalyzerSettings()>;
    using Write = std::function<void (AnalyzerSettings)>;
    AnalyzerPopover (Read read, Write write);
    ~AnalyzerPopover() override;

    // The footer owns layout. Its caller keeps the label, button and popover alive.
    void attachTo (PluginFooter&, AnalyzerButton&, juce::Label&);

    // Opens above button, its left edge at alignTo's (the footer's "Analyzer" label).
    void openFrom (juce::Component& button, juce::Component& alignTo);

    // After one of its controls changes a setting.
    std::function<void()> onSettingsChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class SourceButton;
    class PeakHoldButton;
    class TiltRow;

    // Shows the settings the processor holds.
    void show();
    void tick (double seconds) override;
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
