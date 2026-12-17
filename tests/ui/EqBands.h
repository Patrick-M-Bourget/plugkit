#pragma once

// A plugin for the tests of the EQ display lifted from eq1: Bands 2 to 6 declared with eq1's parameter IDs, ranges and
// Shape and Placement choices, a Dynamic Range and a Threshold, and Band 1 as "low_cut" alone (reverb1's Low Cut), with
// the mapping BandParameters takes and Band 1 made fixed.

#include "plugkit/ui/eq/BandParameters.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

namespace eqtest
{
namespace eq = plugkit::ui::eq;
constexpr int slots = 6;

// A plugin with Bands 2 to 6 as eq1 declares them, a Dynamic Range and a Threshold, and Band 1 as "low_cut" alone.
class BandsProcessor : public juce::AudioProcessor
{
public:
    BandsProcessor() : BandsProcessor (layout()) {}
    explicit BandsProcessor (juce::AudioProcessorValueTreeState::ParameterLayout fields)
        : state (*this, nullptr, "bands", std::move (fields)) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        const juce::NormalisableRange<float> frequency (10.0f, 30000.0f, 0.0f, 0.2f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "low_cut", 1 }, "Low Cut", frequency, 20.0f));
        for (int slot = 2; slot <= slots; ++slot)
        {
            const auto id = [slot] (const char* name) { return juce::ParameterID { "band" + juce::String (slot) + "_" + name, 1 }; };
            const auto name = "Band " + juce::String (slot);
            layout.add (std::make_unique<juce::AudioParameterBool> (id ("in_use"), name + " In Use", false),
                        std::make_unique<juce::AudioParameterBool> (id ("bypass"), name + " Bypass", false),
                        std::make_unique<juce::AudioParameterChoice> (id ("shape"), name + " Shape", eq::shapeNames(), 0),
                        std::make_unique<juce::AudioParameterFloat> (id ("frequency"), name + " Frequency", frequency, 1000.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("gain"), name + " Gain", juce::NormalisableRange<float> (-30.0f, 30.0f), 0.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("q"), name + " Q", juce::NormalisableRange<float> (0.025f, 40.0f, 0.0f, 0.3f), 1.0f),
                        std::make_unique<juce::AudioParameterFloat> (id ("slope"), name + " Slope", juce::NormalisableRange<float> (6.0f, 96.0f), 12.0f),
                        std::make_unique<juce::AudioParameterBool> (id ("brickwall"), name + " Brickwall", false),
                        std::make_unique<juce::AudioParameterChoice> (id ("placement"), name + " Placement", eq::placementNames(), 0),
                        std::make_unique<juce::AudioParameterFloat> (id ("dynamic_range"), name + " Dynamic Range", juce::NormalisableRange<float> (-30.0f, 30.0f), 0.0f),
                        std::make_unique<juce::AudioParameterBool> (id ("dynamics_bypass"), name + " Dynamics Bypass", false),
                        std::make_unique<juce::AudioParameterFloat> (id ("threshold"), name + " Threshold", juce::NormalisableRange<float> (-80.0f, 0.0f), -30.0f));
        }
        return layout;
    }

    const juce::String getName() const override { return "Bands"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

// Band 1 is "low_cut"'s Frequency alone; the rest are "band<N>_<field>".
inline juce::String bandId (int slot, const juce::String& name)
{
    if (slot == 1)
        return name == eq::field::frequency ? "low_cut" : "";
    return "band" + juce::String (slot) + "_" + name;
}

// The fixed Band 1's settings beyond its Frequency: a 12 dB/oct Low Cut.
inline plugkit::BandSettings lowCutBand() { return { .shape = plugkit::Shape::LowCut, .frequency = 20.0, .q = 0.7, .slope = 12.0 }; }
} // namespace eqtest
