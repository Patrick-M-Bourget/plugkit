#pragma once

// New in plugkit (plugkit#92): what comp1's, gate1's and limiter1's plugin/Parameters.cpp each wrote for themselves
// (comp1 at 93a3e1e, gate1 at 655277c, limiter1 at d7a4e4b): the travel of a host parameter's range (linear, log,
// stepped, skewed, square root), its fixed-precision text, and the host parameters made from one row each, so a
// plugin declares each parameter once, in one table, in the order hosts list them.

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <variant>
#include <vector>

namespace plugkit::ui::parameterTable
{

// ---- Travel: how a range's values spread along a host's 0 to 1 -------------------------------------------------
// Each but skewed runs its maths in double, so a value set by the host survives save and reload exactly; skewed is
// JUCE's own skew, in float, as the plugins' copies were.

// Evenly.
juce::NormalisableRange<float> linear (double low, double high);
// Evenly in log space, as times, frequencies and Q are heard: each doubling takes the same travel. low must be above 0.
juce::NormalisableRange<float> logarithmic (double low, double high);
// Evenly, in steps of step from low (a filter's Slope in 6 dB/oct steps).
juce::NormalisableRange<float> stepped (double low, double high, double step);
// Evenly, skewed so centre sits halfway: more travel below centre where centre is low in the range (Hold from 0 ms,
// 50 ms halfway).
juce::NormalisableRange<float> skewed (double low, double high, double centre);
// Evenly in the square root of the value, so the short end gets most of the travel (limiter1's Attack from 0 ms).
juce::NormalisableRange<float> squareRoot (double low, double high);

// The same, from anything with a low and a high (each plugin's ParameterRange).
template <typename Range>
juce::NormalisableRange<float> linear (const Range& r) { return linear (r.low, r.high); }
template <typename Range>
juce::NormalisableRange<float> logarithmic (const Range& r) { return logarithmic (r.low, r.high); }
template <typename Range>
juce::NormalisableRange<float> stepped (const Range& r, double step) { return stepped (r.low, r.high, step); }
template <typename Range>
juce::NormalisableRange<float> skewed (const Range& r, double centre) { return skewed (r.low, r.high, centre); }
template <typename Range>
juce::NormalisableRange<float> squareRoot (const Range& r) { return squareRoot (r.low, r.high); }

// ---- Text -------------------------------------------------------------------------------------------------------

// Text with a fixed count of decimals, labelled label (the unit, which hosts show beside it), read back as the number
// it starts with: so value -> text -> value -> text round-trips.
juce::AudioParameterFloatAttributes fixedText (int decimals, const juce::String& label);

// ---- Rows -------------------------------------------------------------------------------------------------------
// IDs are stable: hosts store them in sessions and automation, so a row's id never changes, and each is version 1.

// A continuous parameter: its range (travel above), default (a plain value, as the Engine's Settings hold it), and
// text (fixedText, or the plugin's own attributes).
struct Float
{
    juce::String id, name;
    juce::NormalisableRange<float> range;
    double defaultValue = 0.0;
    juce::AudioParameterFloatAttributes attributes {};
    // What it does, in a line, for the help strip (staple::setHelp): optional, last so rows without it read as before.
    juce::String help {};
};

// An on/off switch.
struct Bool
{
    juce::String id, name;
    bool defaultValue = false;
    bool automatable = true;
    juce::String help {};
};

// A choice of names, stored in sessions by index, so their order never changes; the default is an index.
struct Choice
{
    juce::String id, name;
    juce::StringArray choices;
    int defaultIndex = 0;
    bool automatable = true;
    juce::String label {};
    juce::String help {};
};

using Row = std::variant<Float, Bool, Choice>;

// The host parameter a row describes.
std::unique_ptr<juce::RangedAudioParameter> make (const Row& row);
// Each row's host parameter added to layout, in the rows' order.
void addTo (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const std::vector<Row>& rows);
// A row's id and its help line.
const juce::String& idOf (const Row& row);
const juce::String& helpOf (const Row& row);
// The help line of the row with id, for the control that sets it (staple::setHelp); empty when there's no such row.
juce::String helpOf (const std::vector<Row>& rows, const juce::String& id);

// ---- Checks -----------------------------------------------------------------------------------------------------

// The parameters whose text doesn't round-trip, each named with the value it failed at: for each of steps + 1 values
// evenly along its travel, the value's text, read back, must give a value whose text is the same. A plugin's test
// checks its whole table with it (empty: every parameter round-trips).
// The ids of the rows with no help line: a plugin that keeps its help in its table checks this is empty.
juce::StringArray rowsWithoutHelp (const std::vector<Row>& rows);
juce::StringArray textRoundTripFailures (const juce::Array<juce::AudioProcessorParameter*>& parameters, int steps = 64);

} // namespace plugkit::ui::parameterTable
