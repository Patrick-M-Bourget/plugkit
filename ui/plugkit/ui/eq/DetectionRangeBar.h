#pragma once

#include "plugkit/ui/EditorTick.h"
#include "plugkit/ui/staple/controls/RangeBar.h"

#include "plugkit/ui/eq/BandPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace plugkit::ui::eq
{


// The Free Detection Range of the Band the Band panel shows, as plugkit's range bar on the display just above the
// panel: in the Band's colour, its handles attached to the
// Band's Detection Low and High. Shown while that Band is a Dynamic Band, not Bypassed, on a Free Detection Range.
//
// The bar's own edits keep Detection Low at most Detection High / 1.25, both within 20 Hz to 20 kHz (the range bar's
// limits). Typed values and Host Automation aren't held to that: the Engine takes the limits in any order. It follows
// the Band on the editor's tick (EditorTick), and the panel as it moves.
class DetectionRangeBar final : public staple::RangeBar, private EditorTick::Client, private juce::ComponentListener
{
public:
    DetectionRangeBar (BandParameters& bands, plugkit::ui::eq::BandPanel& panel);
    ~DetectionRangeBar() override;

    // Where the display is in the parent: the bar spans its width and sits above the panel.
    void setDisplayBounds (juce::Rectangle<int> display);

private:
    void tick (double) override { update(); }
    void componentMovedOrResized (juce::Component&, bool, bool) override;
    void componentVisibilityChanged (juce::Component&) override;
    void update();

    BandParameters& bands;
    plugkit::ui::eq::BandPanel& panel;
    juce::Rectangle<int> display;
    int slot = 0;
    using SliderAttachment = juce::SliderParameterAttachment;
    std::unique_ptr<SliderAttachment> lowAttachment, highAttachment;
};

} // namespace plugkit::ui::eq
