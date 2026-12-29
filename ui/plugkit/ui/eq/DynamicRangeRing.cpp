// Copied from eq1's plugin/DynamicRangeRing.cpp (eq1 at d715e43), made generic over BandEditing and EqHost; listed in
// eq1#231.

#include "plugkit/ui/eq/DynamicRangeRing.h"

#include "plugkit/ui/staple/Tokens.h"
#include "plugkit/ui/staple/controls/ParseValue.h"

#include <cmath>

namespace plugkit::ui::eq
{

DynamicRangeRing::DynamicRangeRing (EqHost& h, BandEditing& e, staple::Knob& gain) : RangeRing (gain, "Dynamic Range"), host (h), editing (e)
{
    staple::useUnitEntry (*this, "dB");
    liveValue = [this] { return liveGain(); };
    bypassed = [this] { return slot != 0 && editing.band (slot).dynamicsBypass; };
}

void DynamicRangeRing::show (int newSlot)
{
    restart();
    slot = newSlot;
    attachment.reset();
    auto* parameter = slot != 0 ? editing.parameters().find (slot, field::dynamicRange) : nullptr;
    if (parameter == nullptr)
    {
        setActive (false);
        return;
    }
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (editing.parameters().state(), parameter->getParameterID(), *this);
    describe (*parameter);
    setActive (true);
}

std::optional<double> DynamicRangeRing::liveGain() const
{
    if (slot == 0)
        return std::nullopt;
    const auto band = editing.band (slot);
    const auto* globalBypass = host.globalBypass();
    if (band.dynamicsBypass || band.eq.bypass || (globalBypass != nullptr && globalBypass->load() >= 0.5f))
        return std::nullopt;
    // Live Gain is heard under Gain Scale, the ring shows stored dB: its movement from the heard Gain, unscaled, is
    // drawn from the stored Gain.
    const double scale = editing.parameters().gainScale();
    const double movement = host.liveGainDb (slot) - knob.getValue() * scale;
    if (host.hasProcessedAudio() && scale > 0.0 && std::abs (movement) >= staple::tokens::knob::liveGainMinimum)
        return knob.getValue() + movement / scale;
    return std::nullopt;
}

} // namespace plugkit::ui::eq
