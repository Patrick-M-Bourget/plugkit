#pragma once

// Copied from eq1's plugin/ValueText.h (eq1 at dbb1127), in namespace plugkit::ui::valueText; listed in eq1#231.

#include "plugkit/NoteValue.h"

#include <juce_core/juce_core.h>

// Values as the editor writes them, in eq1's style, in one place for every plugin: Frequency, dB, Slope, percent,
// time, Ratio, a multiplier, a plain number, Q, semitones, loudness and a Note Value. A plugin writes no number
// formatter of its own (scripts/check.sh design flags one). Every display and readout uses these, and so does the
// accessibility text built from them. A parameter's own text, which hosts show and save, is the parameter's
// (Parameters.cpp), not these; typed text is parsed by staple::parseValue.
namespace plugkit::ui::valueText
{

// How many decimals a Frequency shows: below 100 Hz, from 100 Hz to 1 kHz, from 1 kHz to 10 kHz and from
// 10 kHz. The default is the Staple design's: whole Hz, then kHz to 2 decimals, 1 from 10 kHz.
struct FrequencyDecimals
{
    int belowHundredHz = 0, hz = 0, kHz = 2, fromTenKHz = 1;
};

// "85 Hz", "999 Hz", "1.00 kHz", "12.5 kHz". The unit and the decimals follow the value as shown: 999.7 Hz
// in whole Hz rounds to 1000, so it reads "1.00 kHz".
juce::String frequency (double hz, FrequencyDecimals decimals = {});

// A Frequency grid label: "20", "500", "1k", "20k".
juce::String frequencyLabel (double hz);

// How a signed dB value is written.
struct DbFormat
{
    int decimals = 1;
    bool unit = true;        // " dB" after it
    bool plusAtZero = false; // "+0.0 dB" rather than "0.0 dB"
    bool plus = true;        // "+6.0 dB" above zero; false for an amount that is never below zero ("6.0 dB")
};

// Signed, with a true minus sign (U+2212) and a plus where above zero: "+3.0 dB", "0.0 dB", "−3.0 dB".
// A value that rounds to zero is zero ("0.0 dB", never "−0.0 dB"); minus infinity is "−inf dB".
juce::String signedDb (double db, DbFormat format = {});

// A Slope: "12 dB/oct", or "37.5 dB/oct" where it is not within 0.05 of a whole number.
juce::String slope (double dbPerOctave);

// Whole percent, with a true minus below zero: "100%", "−40%".
juce::String percent (double value);

// How many decimals a time shows: below 10 ms, from 10 ms to 1 s, from 1 s to 10 s and from 10 s. The default
// follows Frequency's: 1 decimal under 10 ms, whole ms, then seconds to 2 decimals, 1 from 10 s.
struct TimeDecimals
{
    int belowTenMs = 1, ms = 0, s = 2, fromTenS = 1;
};

// A time given in ms: "2.5 ms", "150 ms", "1.20 s", "12.5 s", with a true minus below zero. The unit and the
// decimals follow the value as shown: 999.7 ms in whole ms rounds to 1000, so it reads "1.00 s".
juce::String time (double ms, TimeDecimals decimals = {});

// Reverb decay in seconds, including a parameter's infinite endpoint.
juce::String decay (double seconds, double infiniteAt);
// Limiter ceiling with the active peak standard.
juce::String ceiling (double db, bool truePeak);

// A time offset, signed as signed dB is: "+3.0 ms", "0.0 ms", "−3.0 ms" (delay1's Feel).
juce::String signedTime (double ms, TimeDecimals decimals = { .belowTenMs = 1, .ms = 1 });

// A Ratio: "4:1", "4.5:1", "4.29:1" (up to 2 decimals, never a trailing zero), "∞:1" at infinity.
juce::String ratio (double ratio);

// A multiplier to 1 decimal with a true times sign: "×0.5", "×1.5" (reverb1's Low Decay and High Decay).
juce::String multiplier (double factor);

// An editable decay factor keeps two decimals and places the unit after the number ("1.25×").
juce::String decayMultiplier (double factor);

// A plain number, its decimals by size: 2 below 1, 1 below 10, then whole ("0.25", "2.5", "40"), with a true minus.
juce::String number (double value);

// A Q, to 2 decimals unless given more: "0.71", "1.00", "12.00" (eq1's band readout); "0.707" to 3. The caller
// writes "Q " before it.
juce::String q (double value, int decimals = 2);

// Whole semitones, signed with a true minus: "+7 st", "0 st", "−12 st"; with unit false, "+7", "0", "−12" (reverb1's
// Shimmer Pitch segments).
juce::String semitones (int value, bool unit = true);

// A loudness: "−14.2 LUFS", one decimal with a true minus, or "−inf LUFS" for silence (as loudness::lufsOf gives it).
juce::String lufs (double value);

// A loudness range or a distance in loudness: "6.3 LU", one decimal, unsigned unless below zero.
juce::String lu (double value);

// A Note Value as its choice reads: "1/8", "1/8 dotted", "1/4 triplet", "1 bar".
juce::String noteValue (plugkit::NoteValue value);

// Every Note Value of a count-long list (plugkit::noteValueAt), in its order, as their choices read: the names of a
// Note Value parameter's choices (delay1's Time and reverb1's Pre-delay and Gate Hold Note Values).
juce::StringArray noteValueNames (int count);

} // namespace plugkit::ui::valueText
