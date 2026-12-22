// Copied from eq1's plugin/ValueText.cpp (eq1 at dbb1127), in namespace plugkit::ui::valueText; listed in eq1#231.

#include "ValueText.h"

#include <cmath>

namespace plugkit::ui::valueText
{

namespace
{
// The true minus sign, U+2212, that signed values are written with.
const juce::String& minus()
{
    static const juce::String sign = juce::String::charToString (0x2212);
    return sign;
}

// value to a fixed number of decimals, a half rounded away from zero ("2.3" for 2.25 to 1 decimal).
// juce::String (value, 0) would write every digit it has.
juce::String fixed (double value, int decimals)
{
    const double scale = std::pow (10.0, decimals);
    const double rounded = std::round (value * scale) / scale;
    return decimals > 0 ? juce::String (rounded, decimals) : juce::String (juce::roundToInt (rounded));
}

// value to decimals, as a number: what it reads as.
double shown (double value, int decimals) { return fixed (value, decimals).getDoubleValue(); }

// A magnitude in ms in its unit and decimals, by TimeDecimals' four spans.
juce::String unsignedTime (double ms, TimeDecimals decimals)
{
    const int msDecimals = shown (ms, decimals.belowTenMs) < 10.0 ? decimals.belowTenMs : decimals.ms;
    if (shown (ms, msDecimals) < 1000.0)
        return fixed (ms, msDecimals) + " ms";
    const double s = ms / 1000.0;
    return fixed (s, shown (s, decimals.s) < 10.0 ? decimals.s : decimals.fromTenS) + " s";
}

// "0", "0.0", "0.00": whether text, written to some decimals, is zero.
bool isZero (const juce::String& text) { return text.retainCharacters ("123456789").isEmpty(); }
} // namespace

juce::String frequency (double hz, FrequencyDecimals decimals)
{
    const int hzDecimals = shown (hz, decimals.belowHundredHz) < 100.0 ? decimals.belowHundredHz : decimals.hz;
    if (shown (hz, hzDecimals) < 1000.0)
        return fixed (hz, hzDecimals) + " Hz";
    const double kHz = hz / 1000.0;
    return fixed (kHz, shown (kHz, decimals.kHz) < 10.0 ? decimals.kHz : decimals.fromTenKHz) + " kHz";
}

juce::String frequencyLabel (double hz)
{
    return hz >= 1000.0 ? juce::String (juce::roundToInt (hz / 1000.0)) + "k" : juce::String (juce::roundToInt (hz));
}

juce::String signedDb (double db, DbFormat format)
{
    const juce::String unit = format.unit ? " dB" : "";
    if (std::isinf (db))
        return (db < 0.0 ? minus() : (format.plus ? "+" : "")) + "inf" + unit;
    const auto magnitude = fixed (std::abs (db), format.decimals);
    const bool zero = juce::exactlyEqual (magnitude.getDoubleValue(), 0.0);
    const juce::String plus = format.plus ? "+" : "";
    const juce::String sign = zero ? (format.plusAtZero ? plus : "") : (db < 0.0 ? minus() : plus);
    return sign + magnitude + unit;
}

juce::String lufs (double value)
{
    if (! std::isfinite (value))
        return minus() + "inf LUFS";
    return signedDb (value, { .unit = false, .plus = false }) + " LUFS";
}

juce::String lu (double value)
{
    if (! std::isfinite (value))
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")); // an en dash: no reading yet
    return signedDb (value, { .unit = false, .plus = false }) + " LU";
}

juce::String slope (double dbPerOctave)
{
    const bool whole = std::abs (dbPerOctave - std::round (dbPerOctave)) < 0.05;
    return fixed (dbPerOctave, whole ? 0 : 1) + " dB/oct";
}

juce::String percent (double value)
{
    const int rounded = juce::roundToInt (value);
    return (rounded < 0 ? minus() : juce::String()) + juce::String (std::abs (rounded)) + "%";
}

juce::String time (double ms, TimeDecimals decimals)
{
    const auto magnitude = unsignedTime (std::abs (ms), decimals);
    return (ms < 0.0 && ! isZero (magnitude) ? minus() : juce::String()) + magnitude;
}

juce::String decay (double seconds, double infiniteAt)
{
    return std::isinf (seconds) || seconds >= infiniteAt ? juce::String ("Infinite") : time (seconds * 1000.0);
}

juce::String ceiling (double db, bool truePeak)
{
    return signedDb (db, { .unit = false }) + (truePeak ? " dBTP" : " dBFS");
}

juce::String signedTime (double ms, TimeDecimals decimals)
{
    const auto magnitude = unsignedTime (std::abs (ms), decimals);
    return (isZero (magnitude) ? juce::String() : ms < 0.0 ? minus() : juce::String ("+")) + magnitude;
}

juce::String ratio (double ratio)
{
    if (std::isinf (ratio))
        return juce::String::charToString (0x221e) + ":1";
    auto text = fixed (ratio, 2);
    if (text.containsChar ('.'))
        text = text.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return text + ":1";
}

juce::String multiplier (double factor) { return juce::String::charToString (0x00d7) + fixed (factor, 1); }

juce::String decayMultiplier (double factor) { return fixed (factor, 2) + juce::String::charToString (0x00d7); }

juce::String q (double value, int decimals) { return fixed (value, decimals); }

juce::String semitones (int value, bool unit)
{
    const auto text = (value < 0 ? minus() : value > 0 ? juce::String ("+") : juce::String()) + juce::String (std::abs (value));
    return unit ? text + " st" : text;
}

juce::String number (double value)
{
    const double magnitude = std::abs (value);
    const int decimals = shown (magnitude, 2) < 1.0 ? 2 : shown (magnitude, 1) < 10.0 ? 1 : 0;
    const auto text = fixed (magnitude, decimals);
    return (value < 0.0 && ! isZero (text) ? minus() : juce::String()) + text;
}

juce::String noteValue (plugkit::NoteValue value)
{
    juce::String text (plugkit::noteLengthName (value.length));
    if (value.feel != plugkit::NoteFeel::straight)
        text << " " << plugkit::noteFeelName (value.feel);
    return text;
}

juce::StringArray noteValueNames (int count)
{
    juce::StringArray names;
    for (int index = 0; index < count; ++index)
        names.add (noteValue (plugkit::noteValueAt (index, count)));
    return names;
}

} // namespace plugkit::ui::valueText
