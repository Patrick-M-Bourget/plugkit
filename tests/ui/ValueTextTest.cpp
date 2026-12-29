// Copied from eq1's tests/plugin/ValueTextTest.cpp (eq1 at dbb1127); listed in eq1#231.

#include "plugkit/ui/ValueText.h"

#include "plugkit/ui/ReverbSpaceText.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>

namespace valueText = plugkit::ui::valueText;

TEST_CASE ("A Frequency reads in whole Hz below 1 kHz, then kHz to 2 decimals, 1 from 10 kHz")
{
    CHECK (valueText::frequency (20.0) == "20 Hz");
    CHECK (valueText::frequency (85.4) == "85 Hz");
    CHECK (valueText::frequency (999.4) == "999 Hz");
    // Rounding to 1000 Hz goes over to kHz.
    CHECK (valueText::frequency (999.9) == "1.00 kHz");
    CHECK (valueText::frequency (1000.0) == "1.00 kHz");
    CHECK (valueText::frequency (4500.0) == "4.50 kHz");
    CHECK (valueText::frequency (9994.0) == "9.99 kHz");
    // Rounding to 10.00 kHz goes over to 1 decimal.
    CHECK (valueText::frequency (9996.0) == "10.0 kHz");
    CHECK (valueText::frequency (12500.0) == "12.5 kHz");
    CHECK (valueText::frequency (20000.0) == "20.0 kHz");
}

TEST_CASE ("A Frequency's decimals can differ in each of its four spans")
{
    const valueText::FrequencyDecimals card { .belowHundredHz = 1, .hz = 0, .kHz = 2, .fromTenKHz = 2 };
    CHECK (valueText::frequency (85.0, card) == "85.0 Hz");
    CHECK (valueText::frequency (99.94, card) == "99.9 Hz");
    // 99.96 shows as 100.0 at 1 decimal, so it is past 100 Hz: whole Hz.
    CHECK (valueText::frequency (99.96, card) == "100 Hz");
    CHECK (valueText::frequency (850.0, card) == "850 Hz");
    CHECK (valueText::frequency (12500.0, card) == "12.50 kHz");

    const valueText::FrequencyDecimals ghost { .belowHundredHz = 1, .hz = 1 };
    CHECK (valueText::frequency (850.0, ghost) == "850.0 Hz");
    CHECK (valueText::frequency (999.94, ghost) == "999.9 Hz");
    CHECK (valueText::frequency (999.96, ghost) == "1.00 kHz");
    CHECK (valueText::frequency (12500.0, ghost) == "12.5 kHz");
}

TEST_CASE ("A Frequency grid label is whole Hz below 1 kHz, then whole kHz with a k")
{
    CHECK (valueText::frequencyLabel (20.0) == "20");
    CHECK (valueText::frequencyLabel (500.0) == "500");
    CHECK (valueText::frequencyLabel (1000.0) == "1k");
    CHECK (valueText::frequencyLabel (20000.0) == "20k");
}

TEST_CASE ("Signed dB has a plus above zero, a true minus below, and no sign at zero")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::signedDb (3.0) == "+3.0 dB");
    CHECK (valueText::signedDb (-3.0) == minus + "3.0 dB");
    CHECK (valueText::signedDb (0.0) == "0.0 dB");
    CHECK (valueText::signedDb (-0.0) == "0.0 dB");
    // Rounding: to the decimals shown, and a value that rounds to zero is zero.
    CHECK (valueText::signedDb (2.25, { .decimals = 2 }) == "+2.25 dB");
    CHECK (valueText::signedDb (-1.84) == minus + "1.8 dB");
    CHECK (valueText::signedDb (2.25) == "+2.3 dB");
    CHECK (valueText::signedDb (-2.25) == minus + "2.3 dB");
    CHECK (valueText::signedDb (0.04) == "0.0 dB");
    CHECK (valueText::signedDb (-0.004, { .decimals = 2 }) == "0.00 dB");
    CHECK (valueText::signedDb (-12.0, { .decimals = 2 }) == minus + "12.00 dB");
    // Whole, without the unit, as the grid's labels.
    CHECK (valueText::signedDb (6.0, { .decimals = 0, .unit = false }) == "+6");
    CHECK (valueText::signedDb (-6.0, { .decimals = 0, .unit = false }) == minus + "6");
    CHECK (valueText::signedDb (0.0, { .decimals = 0, .unit = false }) == "0");
    // A plus at zero, as the Output readout shows.
    CHECK (valueText::signedDb (0.0, { .plusAtZero = true }) == "+0.0 dB");
    CHECK (valueText::signedDb (-0.04, { .plusAtZero = true }) == "+0.0 dB");
    CHECK (valueText::signedDb (-std::numeric_limits<double>::infinity()) == minus + "inf dB");
}

TEST_CASE ("A Slope reads in whole dB/oct, or to 1 decimal off a whole number")
{
    CHECK (valueText::slope (12.0) == "12 dB/oct");
    CHECK (valueText::slope (36.97) == "37 dB/oct");
    CHECK (valueText::slope (37.5) == "37.5 dB/oct");
    CHECK (valueText::slope (4.5) == "4.5 dB/oct");
    CHECK (valueText::slope (0.5) == "0.5 dB/oct");
}

TEST_CASE ("A percent is whole, with a true minus below zero")
{
    CHECK (valueText::percent (100.0) == "100%");
    CHECK (valueText::percent (49.6) == "50%");
    CHECK (valueText::percent (0.0) == "0%");
    CHECK (valueText::percent (-0.4) == "0%");
    CHECK (valueText::percent (-40.0) == juce::String::charToString (0x2212) + "40%");
}

TEST_CASE ("dB without a plus, for an amount that is never below zero")
{
    CHECK (valueText::signedDb (6.0, { .plus = false }) == "6.0 dB");
    CHECK (valueText::signedDb (0.0, { .plusAtZero = true, .plus = false }) == "0.0 dB");
    CHECK (valueText::signedDb (-6.0, { .plus = false }) == juce::String::charToString (0x2212) + "6.0 dB");
}

TEST_CASE ("A time reads to 1 decimal under 10 ms, whole ms to 1 s, then s to 2 decimals, 1 from 10 s")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::time (0.0) == "0.0 ms");
    CHECK (valueText::time (2.54) == "2.5 ms");
    CHECK (valueText::time (9.94) == "9.9 ms");
    // Rounding to 10.0 ms goes over to whole ms.
    CHECK (valueText::time (9.96) == "10 ms");
    CHECK (valueText::time (150.4) == "150 ms");
    CHECK (valueText::time (999.4) == "999 ms");
    // Rounding to 1000 ms goes over to seconds.
    CHECK (valueText::time (999.7) == "1.00 s");
    CHECK (valueText::time (1200.0) == "1.20 s");
    CHECK (valueText::time (9996.0) == "10.0 s");
    CHECK (valueText::time (12500.0) == "12.5 s");
    CHECK (valueText::time (-150.0) == minus + "150 ms");
    CHECK (valueText::time (-0.01) == "0.0 ms");
    CHECK (valueText::time (2.0, { .belowTenMs = 2 }) == "2.00 ms");
}

TEST_CASE ("A time offset is signed as signed dB is, to 1 decimal in ms")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::signedTime (3.0) == "+3.0 ms");
    CHECK (valueText::signedTime (-3.0) == minus + "3.0 ms");
    CHECK (valueText::signedTime (0.0) == "0.0 ms");
    CHECK (valueText::signedTime (-0.04) == "0.0 ms");
    CHECK (valueText::signedTime (25.0) == "+25.0 ms");
}

TEST_CASE ("A Ratio has up to 2 decimals and no trailing zero, and infinity is the infinity sign")
{
    CHECK (valueText::ratio (4.0) == "4:1");
    CHECK (valueText::ratio (4.5) == "4.5:1");
    CHECK (valueText::ratio (4.286) == "4.29:1");
    CHECK (valueText::ratio (1.999) == "2:1");
    CHECK (valueText::ratio (std::numeric_limits<double>::infinity()) == juce::String::charToString (0x221e) + ":1");
}

TEST_CASE ("A multiplier reads to 1 decimal after a true times sign")
{
    const auto times = juce::String::charToString (0x00d7);
    CHECK (valueText::multiplier (0.5) == times + "0.5");
    CHECK (valueText::multiplier (1.0) == times + "1.0");
    CHECK (valueText::multiplier (1.54) == times + "1.5");
}

TEST_CASE ("An editable decay multiplier keeps hundredths before the times sign")
{
    const auto times = juce::String::charToString (0x00d7);
    CHECK (valueText::decayMultiplier (1.5) == "1.50" + times);
    CHECK (valueText::decayMultiplier (0.25) == "0.25" + times);
}

TEST_CASE ("A plain number has 2 decimals below 1, 1 below 10, then none")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::number (0.25) == "0.25");
    CHECK (valueText::number (0.999) == "1.0");
    CHECK (valueText::number (2.54) == "2.5");
    CHECK (valueText::number (9.96) == "10");
    CHECK (valueText::number (40.4) == "40");
    CHECK (valueText::number (-2.5) == minus + "2.5");
    CHECK (valueText::number (-0.001) == "0.00");
}

TEST_CASE ("A Note Value reads as its choice: the length, then its feel")
{
    using plugkit::NoteFeel;
    using plugkit::NoteLength;
    CHECK (valueText::noteValue ({ NoteLength::eighth, NoteFeel::straight }) == "1/8");
    CHECK (valueText::noteValue ({ NoteLength::eighth, NoteFeel::dotted }) == "1/8 dotted");
    CHECK (valueText::noteValue ({ NoteLength::quarter, NoteFeel::triplet }) == "1/4 triplet");
    CHECK (valueText::noteValue ({ NoteLength::bar, NoteFeel::straight }) == "1 bar");
}

TEST_CASE ("A Note Value list's names are each of its Note Values as its choice reads, in the list's order")
{
    for (const int count : { 1, 6, 18 })
    {
        const auto names = valueText::noteValueNames (count);
        REQUIRE (names.size() == count);
        for (int i = 0; i < count; ++i)
            CHECK (names[i] == valueText::noteValue (plugkit::noteValueAt (i, count)));
    }
}

TEST_CASE ("A Q has 2 decimals unless given more")
{
    CHECK (valueText::q (0.7071) == "0.71");
    CHECK (valueText::q (1.0) == "1.00");
    CHECK (valueText::q (12.0) == "12.00");
    CHECK (valueText::q (0.7071, 3) == "0.707");
}

TEST_CASE ("Semitones are whole and signed with a true minus, with or without their unit")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::semitones (7) == "+7 st");
    CHECK (valueText::semitones (0) == "0 st");
    CHECK (valueText::semitones (-12) == minus + "12 st");
    CHECK (valueText::semitones (-12, false) == minus + "12");
    CHECK (valueText::semitones (12, false) == "+12");
}

TEST_CASE ("A loudness reads in LUFS with a true minus, silence as minus infinity; a Loudness Range in LU")
{
    const auto minus = juce::String::charToString (0x2212);
    CHECK (valueText::lufs (-14.24) == minus + "14.2 LUFS");
    CHECK (valueText::lufs (-9.0) == minus + "9.0 LUFS");
    CHECK (valueText::lufs (0.0) == "0.0 LUFS");
    CHECK (valueText::lufs (1.5) == "1.5 LUFS");
    CHECK (valueText::lufs (-std::numeric_limits<double>::infinity()) == minus + "inf LUFS");
    CHECK (valueText::lu (6.26) == "6.3 LU");
    CHECK (valueText::lu (0.0) == "0.0 LU");
}

TEST_CASE ("Decay marks its infinite endpoint and ceiling follows the peak standard")
{
    CHECK (valueText::decay (2.4, 20.0) == "2.40 s");
    CHECK (valueText::decay (20.0, 20.0) == "Infinite");
    CHECK (valueText::decay (std::numeric_limits<double>::infinity(), 20.0) == "Infinite");
    CHECK (valueText::ceiling (0.0, true) == "0.0 dBTP");
    CHECK (valueText::ceiling (0.0, false) == "0.0 dBFS");
}

TEST_CASE ("Reverb Space text reads a stop by name and a blend by percent, rounds over to the next stop, and clamps its ends")
{
    const juce::StringArray names { "Room", "Hall", "Plate" };
    CHECK (plugkit::ui::reverbSpaceText (0.0f, names) == "Room");
    CHECK (plugkit::ui::reverbSpaceText (1.0f, names) == "Hall");
    CHECK (plugkit::ui::reverbSpaceText (2.0f, names) == "Plate");
    CHECK (plugkit::ui::reverbSpaceText (0.25f, names) == "Room 25% Hall");
    CHECK (plugkit::ui::reverbSpaceText (1.5f, names) == "Hall 50% Plate");
    CHECK (plugkit::ui::reverbSpaceText (0.006f, names) == "Room 1% Hall");
    CHECK (plugkit::ui::reverbSpaceText (0.994f, names) == "Room 99% Hall");
    CHECK (plugkit::ui::reverbSpaceText (0.004f, names) == "Room");
    CHECK (plugkit::ui::reverbSpaceText (0.996f, names) == "Hall");
    CHECK (plugkit::ui::reverbSpaceText (1.004f, names) == "Hall");
    CHECK (plugkit::ui::reverbSpaceText (-1.0f, names) == "Room");
    CHECK (plugkit::ui::reverbSpaceText (2.5f, names) == "Plate");
    CHECK (plugkit::ui::reverbSpaceText (5.0f, names) == "Plate");
    const juce::StringArray noNames {};
    CHECK (plugkit::ui::reverbSpaceText (0.5f, noNames) == "");
    const juce::StringArray oneName { "Room" };
    CHECK (plugkit::ui::reverbSpaceText (0.7f, oneName) == "Room");
}
