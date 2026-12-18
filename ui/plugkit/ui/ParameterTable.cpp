#include "ParameterTable.h"

#include <cmath>
#include <limits>

namespace plugkit::ui::parameterTable
{

// Ratio, 1:1 to ∞:1: the travel is the square of 1 - 1/Ratio, the share of the level over Threshold taken off. So ∞:1
// sits at the top, reached exactly, and the low Ratios, where a step is heard most, get the most travel (2:1 at a
// quarter, 4:1 just past half). The maths runs in double, as plugkit's logarithmic travel does.
juce::NormalisableRange<float> compressorRatioRange()
{
    return { 1.0f,
             std::numeric_limits<float>::infinity(),
             [] (float, float, float normalised) {
                 return static_cast<float> (1.0 / (1.0 - std::sqrt (double { normalised })));
             },
             [] (float, float, float value) {
                 const double taken = 1.0 - 1.0 / double { value };
                 return static_cast<float> (taken * taken);
             },
             [] (float, float, float value) { return value; } };
}

// Ratio's text: ∞ at the top, which inf reads as too.
juce::AudioParameterFloatAttributes compressorRatioText()
{
    static const juce::String infinitySign { juce::CharPointer_UTF8 ("\xe2\x88\x9e") };
    return juce::AudioParameterFloatAttributes()
        .withLabel (":1")
        .withStringFromValueFunction ([] (float value, int) { return std::isinf (value) ? infinitySign : juce::String (value, 2); })
        .withValueFromStringFunction ([] (const juce::String& text) {
            const auto trimmed = text.trim();
            if (trimmed == infinitySign || trimmed.equalsIgnoreCase ("inf"))
                return std::numeric_limits<float>::infinity();
            return trimmed.getFloatValue();
        });
}

juce::NormalisableRange<float> linear (double low, double high)
{
    return { static_cast<float> (low), static_cast<float> (high) };
}

juce::NormalisableRange<float> logarithmic (double low, double high)
{
    return { static_cast<float> (low),
             static_cast<float> (high),
             [] (float start, float end, float normalised) {
                 return static_cast<float> (start * std::pow (double { end } / start, double { normalised }));
             },
             [] (float start, float end, float value) {
                 return static_cast<float> (std::log (double { value } / start) / std::log (double { end } / start));
             },
             [] (float, float, float value) { return value; } };
}

juce::NormalisableRange<float> stepped (double low, double high, double step)
{
    return { static_cast<float> (low), static_cast<float> (high), static_cast<float> (step) };
}

juce::NormalisableRange<float> skewed (double low, double high, double centre)
{
    auto range = linear (low, high);
    range.setSkewForCentre (static_cast<float> (centre));
    return range;
}

juce::NormalisableRange<float> squareRoot (double low, double high)
{
    return { static_cast<float> (low),
             static_cast<float> (high),
             [] (float start, float end, float normalised) {
                 const double root = std::sqrt (double { start }) + normalised * (std::sqrt (double { end }) - std::sqrt (double { start }));
                 return static_cast<float> (root * root);
             },
             [] (float start, float end, float value) {
                 return static_cast<float> ((std::sqrt (double { value }) - std::sqrt (double { start }))
                                            / (std::sqrt (double { end }) - std::sqrt (double { start })));
             },
             [] (float, float, float value) { return value; } };
}

juce::AudioParameterFloatAttributes fixedText (int decimals, const juce::String& label)
{
    return juce::AudioParameterFloatAttributes()
        .withLabel (label)
        .withStringFromValueFunction ([decimals] (float value, int) { return juce::String (value, decimals); })
        .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); });
}

juce::AudioParameterFloatAttributes hertzOrOffText (float offAt)
{
    return juce::AudioParameterFloatAttributes()
        .withLabel ("Hz")
        .withStringFromValueFunction ([offAt] (float value, int) {
            return juce::exactlyEqual (value, offAt) ? juce::String ("Off") : juce::String (juce::roundToInt (value));
        })
        .withValueFromStringFunction ([offAt] (const juce::String& text) {
            return text.trim().equalsIgnoreCase ("off") ? offAt : text.getFloatValue();
        });
}

std::unique_ptr<juce::RangedAudioParameter> make (const Row& row)
{
    struct Maker
    {
        std::unique_ptr<juce::RangedAudioParameter> operator() (const Float& f) const
        {
            return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { f.id, 1 }, f.name, f.range, static_cast<float> (f.defaultValue), f.attributes);
        }
        std::unique_ptr<juce::RangedAudioParameter> operator() (const Bool& b) const
        {
            return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { b.id, 1 }, b.name, b.defaultValue,
                                                               juce::AudioParameterBoolAttributes().withAutomatable (b.automatable));
        }
        std::unique_ptr<juce::RangedAudioParameter> operator() (const Choice& c) const
        {
            auto attributes = juce::AudioParameterChoiceAttributes().withAutomatable (c.automatable);
            if (c.label.isNotEmpty())
                attributes = attributes.withLabel (c.label);
            return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { c.id, 1 }, c.name, c.choices, c.defaultIndex, attributes);
        }
    };
    return std::visit (Maker {}, row);
}

void addTo (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const std::vector<Row>& rows)
{
    for (const auto& row : rows)
        layout.add (make (row));
}

juce::StringArray textRoundTripFailures (const juce::Array<juce::AudioProcessorParameter*>& parameters, int steps)
{
    juce::StringArray failures;
    for (auto* parameter : parameters)
    {
        for (int i = 0; i <= steps; ++i)
        {
            const float normalised = static_cast<float> (i) / static_cast<float> (steps);
            const auto text = parameter->getText (normalised, 1024);
            const float back = parameter->getValueForText (text);
            const auto again = parameter->getText (back, 1024);
            if (again != text)
            {
                failures.add (parameter->getName (1024) + " at " + juce::String (normalised, 4) + ": \"" + text + "\" read back as \"" + again + "\"");
                break;
            }
        }
    }
    return failures;
}

} // namespace plugkit::ui::parameterTable
