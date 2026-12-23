// Copied from eq1's plugin/display/HandlesLayer.cpp (eq1 at d715e43); listed in eq1#231.

#include "plugkit/ui/eq/HandlesLayer.h"

#include "plugkit/ui/ValueText.h"
#include "plugkit/ui/eq/BandParameters.h"
#include "plugkit/ui/staple/Fonts.h"
#include "plugkit/ui/staple/Painting.h"

namespace plugkit::ui::eq
{

namespace
{
namespace tokens = staple::tokens;
namespace colour = staple::tokens::colour;
namespace size = staple::tokens::size;

// How far up and right of its handle the readout's card sits.
constexpr float readoutOffset = 12.0f;
} // namespace

HandleStyle handleStyle (const HandleState& state)
{
    return staple::handles::pointStyle ({ .selected = state.selected,
                                          .bypassed = state.bypassed,
                                          .hover = state.hover,
                                          .dragged = state.dragged,
                                          .globalBypass = state.globalBypass },
                                        bandColour (state.slot), bandBypassedColour (state.slot));
}

std::vector<DynamicRangeHandle> dynamicRangeHandles (const DisplayGeometry& geometry, const EqFrame& frame)
{
    namespace token = staple::tokens::dynamicRangeHandle;
    std::vector<DynamicRangeHandle> handles;
    for (int slot = 1; slot <= frame.slots(); ++slot)
    {
        const auto& band = frame.band (slot);
        // A static EQ must never advertise a range handle that cannot be edited.
        if (! band.eq.inUse || (frame.parameters && ! frame.parameters->find (slot, field::dynamicRange)))
            continue;
        const bool alone = frame.selected.size() == 1 && frame.selected.contains (slot);
        const bool shown = ! band.eq.bypass && ! (isDynamic (band) && band.dynamicsBypass)
                           && (alone ? hasGain (band.eq.shape) : isDynamic (band));
        if (! shown)
            continue;
        const auto centre = handleOf (geometry, band.eq);
        const float y = band.dynamicRange != 0.0 ? geometry.yOf (band.eq.gain + band.dynamicRange) : centre.y + token::belowHandle;
        const float hover = frame.hover[static_cast<size_t> (slot - 1)];
        handles.push_back ({ slot,
                           { centre.x, juce::jlimit (token::edgeInset, static_cast<float> (geometry.height) - token::edgeInset, y) },
                           alone ? 1.0f : juce::jmap (hover, token::restingAlpha, 1.0f) });
    }
    return handles;
}

juce::Rectangle<float> dynamicRangeHandleArea (juce::Point<float> centre)
{
    return staple::handles::rangeHandleArea (centre);
}

Readout dragReadout (int slot, const BandSettings& band)
{
    juce::String value = valueText::frequency (band.frequency);
    if (hasGain (band.shape))
        value << "  " << valueText::signedDb (band.gain);
    value << "  Q " << valueText::q (band.q);
    return { "Band " + juce::String (slot), value };
}

namespace
{
void paintReadout (juce::Graphics& g, const DisplayGeometry& geometry, juce::Point<float> handleCentre, const Readout& readout,
                   const juce::Component* owner)
{
    constexpr auto height = static_cast<float> (staple::readoutCard::height);
    const auto box = juce::Rectangle<float> (staple::readoutCardWidth (readout.title, readout.value), height)
                         .withPosition (handleCentre.x + readoutOffset, handleCentre.y - readoutOffset - height)
                         .constrainedWithin (geometry.bounds());
    staple::drawReadoutCard (g, box, readout.title, readout.value, false, owner);
}

} // namespace

void paintHandles (juce::Graphics& g, const DisplayGeometry& geometry, const EqFrame& frame, staple::SoftShadowCache& shadows,
                   juce::Point<float> origin, const juce::Component* owner)
{
    for (const auto& dynamicRangeHandle : dynamicRangeHandles (geometry, frame))
        staple::handles::paintRangeHandle (g, dynamicRangeHandle.centre, bandColour (dynamicRangeHandle.slot), dynamicRangeHandle.alpha);

    // The selected handles go on top.
    const auto draw = [&] (int slot) {
        const auto& band = frame.band (slot).eq;
        const bool selected = frame.selected.contains (slot);
        const auto style = handleStyle ({ .slot = slot,
                                          .selected = selected || slot == frame.soloedSlot,
                                          .bypassed = frame.silent (slot),
                                          .hover = frame.hover[static_cast<size_t> (slot - 1)],
                                          .dragged = frame.dragging && selected,
                                          .globalBypass = frame.globalBypass });
        const auto centre = handleOf (geometry, band, frame.band (slot).mappedHeight);
        staple::handles::paintPoint (g, centre, style, bandColour (slot), shadows, origin);
        if (slot == frame.soloedSlot)
            staple::handles::paintSoloCue (g, centre, style.diameter);
    };
    for (int pass = 0; pass < 2; ++pass)
        for (int slot = 1; slot <= frame.slots(); ++slot)
            if (frame.band (slot).eq.inUse && frame.selected.contains (slot) == (pass == 1))
                draw (slot);

    if (frame.dragging && ! frame.dragCard)
        for (int slot : frame.selected)
        {
            const auto& band = frame.band (slot).eq;
            auto readout = dragReadout (slot, band);
            if (frame.parameters && frame.parameters->isFixed (slot) && isCut (band.shape))
            {
                if (auto* cutoff = frame.parameters->find (slot, field::frequency))
                {
                    readout.title = cutoff->getName (32);
                    readout.value = cutoff->getCurrentValueAsText();
                }
                if (const auto& mapping = frame.parameters->gainMapping (slot); mapping.format)
                    readout.value << "  " << mapping.format (mapping.fromDb (band.gain));
            }
            paintReadout (g, geometry, handleOf (geometry, band, frame.band (slot).mappedHeight), readout, owner);
        }

    if (frame.marquee)
    {
        g.setColour (colour::fill1);
        g.fillRect (*frame.marquee);
        g.setColour (colour::line3);
        g.drawRect (*frame.marquee, 1.0f);
    }

    if (frame.allInUseMessage)
    {
        const auto font = staple::font (size::fs3);
        const juce::String text ("All " + juce::String (frame.slots()) + " Bands are in use");
        const auto box = juce::Rectangle<float> (static_cast<float> (staple::textWidth (font, text)) + 28.0f, 30.0f)
                             .withCentre ({ geometry.bounds().getCentreX(), 12.0f + 15.0f });
        staple::drawSoftShadow (g, box, size::r3, tokens::shadow::shadow1);
        g.setColour (colour::menu);
        g.fillRoundedRectangle (box, size::r3);
        g.setColour (colour::text1);
        g.setFont (font);
        g.drawText (text, box, juce::Justification::centred, false);
    }
}

} // namespace plugkit::ui::eq
