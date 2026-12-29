#include "plugkit/ui/eq/BandParameters.h"

namespace plugkit::ui::eq
{

const juce::StringArray& shapeNames()
{
    static const juce::StringArray names { "Bell",      "Low Shelf", "Low Cut",    "High Shelf", "High Cut",
                                           "Notch",     "Band Pass", "Tilt Shelf", "Flat Tilt",  "All Pass" };
    return names;
}

const juce::StringArray& placementNames()
{
    static const juce::StringArray names { "Stereo", "Left", "Right", "Mid", "Side" };
    return names;
}

BandParameters::BandParameters (juce::AudioProcessorValueTreeState& state, int slots, IdOf ids, std::vector<ExtraField> extraFields)
    : parameters (state), numSlots (slots), idOf (std::move (ids)), extras (std::move (extraFields)),
      detectors (static_cast<size_t> (slots)), fixed (static_cast<size_t> (slots), false), fixedNames (static_cast<size_t> (slots)), fallbacks (static_cast<size_t> (slots)),
      gainMappings (static_cast<size_t> (slots))
{
}

BandParameters::IdOf BandParameters::eq1Ids()
{
    return [] (int slot, const juce::String& name) { return "band" + juce::String (slot) + "_" + name; };
}

juce::RangedAudioParameter* BandParameters::find (int slot, const juce::String& name) const
{
    const auto id = idOf (slot, name);
    return id.isEmpty() ? nullptr : parameters.getParameter (id);
}

std::vector<juce::String> BandParameters::fields() const
{
    std::vector<juce::String> all { field::bypass, field::shape,     field::frequency,    field::gain,          field::q,
                                    field::slope,  field::brickwall, field::placement,    field::dynamicRange, field::dynamicsBypass };
    for (const auto& extra : extras)
        all.push_back (extra.name);
    return all;
}

void BandParameters::setFixed (int slot, const BandSettings& fallback)
{
    fixed[static_cast<size_t> (slot - 1)] = true;
    auto settings = fallback;
    settings.inUse = true;
    fallbacks[static_cast<size_t> (slot - 1)] = settings;
}

void BandParameters::setGainMapping (int slot, GainMapping mapping) { gainMappings[static_cast<size_t> (slot - 1)] = std::move (mapping); }

double BandParameters::gainDbOf (int slot, double plain) const
{
    const auto& mapping = gainMappings[static_cast<size_t> (slot - 1)];
    return mapping.toDb ? mapping.toDb (plain) : plain;
}

double BandParameters::gainPlainOf (int slot, double db) const
{
    const auto& mapping = gainMappings[static_cast<size_t> (slot - 1)];
    return mapping.fromDb ? mapping.fromDb (db) : db;
}

double BandParameters::value (int slot, const juce::String& name, double fallback) const
{
    const auto* parameter = find (slot, name);
    return parameter != nullptr ? static_cast<double> (parameter->convertFrom0to1 (parameter->getValue())) : fallback;
}

DisplayBand BandParameters::read (int slot) const
{
    const auto& f = fallbacks[static_cast<size_t> (slot - 1)];
    const auto flag = [&] (const char* name, bool otherwise) { return value (slot, name, otherwise ? 1.0 : 0.0) >= 0.5; };
    DisplayBand band;
    band.eq.inUse = flag (field::inUse, f.inUse);
    band.eq.bypass = flag (field::bypass, f.bypass);
    band.eq.shape = static_cast<Shape> (juce::roundToInt (value (slot, field::shape, static_cast<double> (f.shape))));
    if (const auto& d = detector (slot); d.enabled)
    {
        band.eq.bypass = d.enabled->getValue() < 0.5f;
        if (d.shape)
        {
            const int index = juce::roundToInt (d.shape->convertFrom0to1 (d.shape->getValue()));
            band.eq.shape = detectorShapes[static_cast<size_t> (juce::jlimit (0, 2, index))];
        }
    }
    band.eq.frequency = value (slot, field::frequency, f.frequency);
    band.eq.gain = find (slot, field::gain) != nullptr ? gainDbOf (slot, value (slot, field::gain, 0.0)) : f.gain;
    band.mappedHeight = isFixed (slot) && bool (gainMapping (slot).toDb);
    band.eq.q = value (slot, field::q, f.q);
    band.eq.slope = value (slot, field::slope, f.slope);
    band.eq.brickwall = flag (field::brickwall, f.brickwall);
    band.eq.placement = static_cast<StereoPlacement> (juce::roundToInt (value (slot, field::placement, static_cast<double> (f.placement))));
    band.dynamicRange = value (slot, field::dynamicRange, 0.0);
    band.dynamicsBypass = flag (field::dynamicsBypass, false);
    return band;
}

} // namespace plugkit::ui::eq
