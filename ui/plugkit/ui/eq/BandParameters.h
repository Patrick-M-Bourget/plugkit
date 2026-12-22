#pragma once

#include <algorithm>

// The host parameters behind a set of Bands, for the EQ display's editing (BandEditing.h) and its frame (EqFrame.h):
// each Band's settings found by a field name ("frequency", "gain", ...), as eq1 names them after its "bandN_" prefix,
// so any plugin's parameter IDs can stand behind the same display. A field a plugin has no parameter for reads from the
// Band's fallback settings and is never written, which is how a fixed Band (reverb1's Low Cut, always in use, its Shape
// never changing) is made. New for plugkit#419; eq1's BandEditing (eq1 at d715e43) read eq1's Parameters directly.

#include "plugkit/ui/eq/EqFrame.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <array>
#include <vector>

namespace plugkit::ui::eq
{

// The field names, eq1's: its parameter IDs are "band" + slot + "_" + field.
namespace field
{
    inline constexpr const char* inUse = "in_use";
    inline constexpr const char* bypass = "bypass";
    inline constexpr const char* shape = "shape";
    inline constexpr const char* frequency = "frequency";
    inline constexpr const char* gain = "gain";
    inline constexpr const char* q = "q";
    inline constexpr const char* slope = "slope";
    inline constexpr const char* brickwall = "brickwall";
    inline constexpr const char* placement = "placement";
    inline constexpr const char* dynamicRange = "dynamic_range";
    inline constexpr const char* dynamicsBypass = "dynamics_bypass";
} // namespace field

// The Shapes' and Stereo Placements' names, in their enumerators' order: what their choice parameters list.
const juce::StringArray& shapeNames();
const juce::StringArray& placementNames();

class BandParameters
{
public:
    // The parameter ID behind a Band's field, or an empty string when the plugin has none.
    using IdOf = std::function<juce::String (int slot, const juce::String& field)>;
    // A field beyond the EQ's and Dynamic Range and Dynamics Bypass, with the value a new or cleared Band takes:
    // eq1's Threshold, Attack, Release and Detection settings. dynamics marks those Clear Dynamics resets. Opt-in:
    // setOnAdd false keeps the slot's value when a Band is added there (eq1's Detection settings), though Paste and
    // Clear Dynamics still set it.
    struct ExtraField
    {
        juce::String name;
        double defaultValue = 0.0;
        bool dynamics = true;
        bool setOnAdd = true;
    };

    BandParameters (juce::AudioProcessorValueTreeState& state, int slots, IdOf idOf, std::vector<ExtraField> extraFields = {});

    // eq1's IDs: "band" + slot + "_" + field.
    static IdOf eq1Ids();

    int slots() const { return numSlots; }
    juce::AudioProcessorValueTreeState& state() const { return parameters; }

    // The parameter behind a field, or nullptr.
    juce::RangedAudioParameter* find (int slot, const juce::String& name) const;
    // Every field the Band has a parameter for: the EQ's, the dynamics' and the extra ones, In Use aside.
    std::vector<juce::String> fields() const;
    const std::vector<ExtraField>& extraFields() const { return extras; }

    // A Band whose missing fields read from fallback, and which can't be deleted, added, Split or have its Shape or
    // Stereo Placement changed: one of the plugin's own controls shown as a Band. Its In Use reads true unless it has
    // a parameter for it.
    void setFixed (int slot, const BandSettings& fallback);
    // Opt a fixed detector node into direct activation on edit. Power is positive,
    // unlike EQ bypass. Only a free detector band supplies the three-shape choice.
    struct Detector
    {
        juce::RangedAudioParameter *enabled = nullptr, *shape = nullptr;
    };
    void setDetector (int slot, juce::RangedAudioParameter& enabled, juce::RangedAudioParameter* shape = nullptr)
    {
        detectors[static_cast<size_t> (slot - 1)] = { &enabled, shape };
    }
    const Detector& detector (int slot) const { return detectors[static_cast<size_t> (slot - 1)]; }
    bool isDetector (int slot) const { return slot >= 1 && slot <= slots() && detector (slot).enabled != nullptr; }
    bool detectorOnly() const
    {
        return ! detectors.empty() && std::all_of (detectors.begin(), detectors.end(), [] (const Detector& d) { return d.enabled != nullptr; });
    }
    static constexpr std::array detectorShapes { Shape::Bell, Shape::LowShelf, Shape::HighShelf };

    // Use the product's name for a permanent filter, independently of the host parameter ID.
    void setFixedName (int slot, juce::String name) { fixedNames[static_cast<size_t> (slot - 1)] = std::move (name); }
    const juce::String& fixedName (int slot) const { return fixedNames[static_cast<size_t> (slot - 1)]; }
    bool isFixed (int slot) const { return fixed[static_cast<size_t> (slot - 1)]; }
    bool allFixed() const { return std::all_of (fixed.begin(), fixed.end(), [] (bool b) { return b; }); }
    // What a missing field reads: the fixed Band's settings, or BandSettings' defaults.
    void setFallback (int slot, const BandSettings& fallback) { fallbacks[static_cast<size_t> (slot - 1)] = fallback; }

    // The Band's stored settings now, its plain values (Gain and Dynamic Range as stored, not heard).
    DisplayBand read (int slot) const;
    // A field's plain value now, or fallback when there is no parameter.
    double value (int slot, const juce::String& name, double fallback) const;

    // Opt-in: a Band whose Gain parameter holds something other than dB (reverb1's Low Decay and High Decay, decay
    // multipliers drawn as shelves): toDb turns the parameter's plain value into the Gain the display draws, fromDb back.
    // Both must rise together. Without one, the parameter holds the Gain in dB.
    struct GainMapping
    {
        std::function<double (double plain)> toDb;
        std::function<double (double db)> fromDb;
        std::function<juce::String (double plain)> format {};

    };
    const GainMapping& gainMapping (int slot) const { return gainMappings[static_cast<size_t> (slot - 1)]; }
    void setGainMapping (int slot, GainMapping mapping);
    // A Band's Gain in dB for its Gain parameter's plain value, and back (the identity without a mapping).
    double gainDbOf (int slot, double plain) const;
    double gainPlainOf (int slot, double db) const;

    // Gain Scale: the heard Gain is the stored one times this (eq1's Gain Scale; 1 elsewhere).
    std::function<double()> gainScale = [] { return 1.0; };

private:
    juce::AudioProcessorValueTreeState& parameters;
    int numSlots;
    IdOf idOf;
    std::vector<ExtraField> extras;
    std::vector<Detector> detectors;
    std::vector<bool> fixed;
    std::vector<juce::String> fixedNames;
    std::vector<BandSettings> fallbacks;
    std::vector<GainMapping> gainMappings;
};

} // namespace plugkit::ui::eq
