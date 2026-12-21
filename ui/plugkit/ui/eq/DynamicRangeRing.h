#pragma once

// Copied from eq1's plugin/DynamicRangeRing.h (eq1 at d715e43), made generic over BandEditing and EqHost; listed in
// eq1#231.

#include "plugkit/ui/eq/BandEditing.h"
#include "plugkit/ui/eq/EqHost.h"
#include "plugkit/ui/staple/controls/RangeRing.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <optional>

namespace plugkit::ui::eq
{

// Dynamic Range as plugkit's range ring around the Band panel's Gain knob (staple::RangeRing draws it and takes its
// drags and keys): the range from Gain to Gain + Dynamic Range, faint under Dynamics Bypass, and the Live Gain's
// movement over it. A slider titled "Band <n> Dynamic Range" for the keyboard and screen readers, attached to the
// shown Band's dynamic_range parameter. A Band set without one leaves it inactive.
class DynamicRangeRing final : public staple::RangeRing
{
public:
    DynamicRangeRing (EqHost& host, BandEditing& editing, staple::Knob& gain);
    // Keep the readout inside the Gain column. The panel already shows the
    // slot, and getTitle() still names the band for keyboard and screen reader users.
    juce::String ringTitle() override { return getName(); }
    // The Band Slot whose Dynamic Range it sets, or 0 for none.
    void show (int slot);
    // A power change during a gesture must release the automation gesture.
    void enablementChanged() override
    {
        if (! isEnabled()) endMouseDrag();
        staple::RangeRing::enablementChanged();
    }
    bool isInteractive() const override { return isEnabled(); }
    // The shown Band has a Dynamic Range parameter.
    bool hasParameter() const { return attachment != nullptr; }

private:
    // The Live Gain as the ring draws it: its movement from the heard Gain, unscaled by Gain Scale, from the stored
    // Gain; none under Dynamics Bypass, Bypass or Global Bypass, before any audio, or while it barely moves.
    std::optional<double> liveGain() const;

    EqHost& host;
    BandEditing& editing;
    int slot = 0;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace plugkit::ui::eq
