#pragma once

// New in plugkit, for a delay time or an LFO rate synced to the host's tempo; no eq1 or comp1 piece syncs.
//
// Note values from 1/64 to 4 bars, each straight, dotted or triplet, and their lengths in quarter notes, seconds and
// samples at a tempo. A bar is a bar of 4/4, four quarter notes, whatever the host's time signature, as synced times
// read in most delays.

#include <array>
#include <cstddef>

namespace plugkit
{

// A note's length before its feel. In this order, shortest first, which never changes, so a choice parameter can
// store the index.
enum class NoteLength
{
    sixtyFourth,
    thirtySecond,
    sixteenth,
    eighth,
    quarter,
    half,
    bar,
    twoBars,
    fourBars
};

// A note's feel: straight, dotted (half as long again) or triplet (two thirds as long). In this order, which never
// changes.
enum class NoteFeel
{
    straight,
    dotted,
    triplet
};

struct NoteValue
{
    NoteLength length = NoteLength::quarter;
    NoteFeel feel = NoteFeel::straight;

    bool operator== (const NoteValue&) const = default;
};

inline constexpr std::array<NoteLength, 9> noteLengths { NoteLength::sixtyFourth, NoteLength::thirtySecond,
                                                         NoteLength::sixteenth,   NoteLength::eighth,
                                                         NoteLength::quarter,     NoteLength::half,
                                                         NoteLength::bar,         NoteLength::twoBars,
                                                         NoteLength::fourBars };
inline constexpr std::array<NoteFeel, 3> noteFeels { NoteFeel::straight, NoteFeel::dotted, NoteFeel::triplet };

// A Note Value choice parameter's list: shortest first, each length straight, dotted then triplet, so a value's index
// is 3 × its length + its feel. A plugin lists count values from 1/64 (delay1 lists 1/64 to 2 bars, 24; reverb1 1/64
// to 1/2, 18), and an index or value past its list is held to the list's ends.
constexpr NoteValue noteValueAt (int index, int count)
{
    const int last = (count < 1 ? 1 : count > 27 ? 27 : count) - 1;
    index = index < 0 ? 0 : index > last ? last : index;
    return { noteLengths[static_cast<std::size_t> (index / 3)], noteFeels[static_cast<std::size_t> (index % 3)] };
}

constexpr int noteValueIndex (NoteValue value, int count)
{
    const int last = (count < 1 ? 1 : count > 27 ? 27 : count) - 1;
    const int index = 3 * static_cast<int> (value.length) + static_cast<int> (value.feel);
    return index > last ? last : index;
}

// A length in quarter notes, before its feel: 1/16 for a 1/64 note, 16 for 4 bars.
constexpr double quarterNotes (NoteLength length)
{
    switch (length)
    {
        case NoteLength::sixtyFourth: return 1.0 / 16.0;
        case NoteLength::thirtySecond: return 1.0 / 8.0;
        case NoteLength::sixteenth: return 1.0 / 4.0;
        case NoteLength::eighth: return 1.0 / 2.0;
        case NoteLength::quarter: return 1.0;
        case NoteLength::half: return 2.0;
        case NoteLength::bar: return 4.0;
        case NoteLength::twoBars: return 8.0;
        case NoteLength::fourBars: return 16.0;
    }
    return 1.0;
}

// How much a feel scales a length: 1, 3/2 or 2/3.
constexpr double feelScale (NoteFeel feel)
{
    switch (feel)
    {
        case NoteFeel::straight: return 1.0;
        case NoteFeel::dotted: return 1.5;
        case NoteFeel::triplet: return 2.0 / 3.0;
    }
    return 1.0;
}

// A note value's length in quarter notes: a dotted 1/8 is 0.75, a 1/4 triplet 2/3.
constexpr double quarterNotes (NoteValue value) { return quarterNotes (value.length) * feelScale (value.feel); }

// A note value's length in seconds at bpm quarter notes a minute (a Transport's tempo()).
constexpr double noteSeconds (NoteValue value, double bpm) { return quarterNotes (value) * 60.0 / bpm; }

// A note value's length in samples at bpm and sampleRate, unrounded: a delay reads between samples.
constexpr double noteSamples (NoteValue value, double bpm, double sampleRate)
{
    return noteSeconds (value, bpm) * sampleRate;
}

// A note value's frequency in Hz at bpm, one cycle a note, for a synced LFO's rate.
constexpr double noteHz (NoteValue value, double bpm) { return 1.0 / noteSeconds (value, bpm); }

// The text a choice parameter shows for a length: "1/64" to "1/2", "1 bar", "2 bars", "4 bars".
constexpr const char* noteLengthName (NoteLength length)
{
    switch (length)
    {
        case NoteLength::sixtyFourth: return "1/64";
        case NoteLength::thirtySecond: return "1/32";
        case NoteLength::sixteenth: return "1/16";
        case NoteLength::eighth: return "1/8";
        case NoteLength::quarter: return "1/4";
        case NoteLength::half: return "1/2";
        case NoteLength::bar: return "1 bar";
        case NoteLength::twoBars: return "2 bars";
        case NoteLength::fourBars: return "4 bars";
    }
    return "";
}

// The text a choice parameter shows for a feel: "", "dotted" or "triplet".
constexpr const char* noteFeelName (NoteFeel feel)
{
    switch (feel)
    {
        case NoteFeel::straight: return "";
        case NoteFeel::dotted: return "dotted";
        case NoteFeel::triplet: return "triplet";
    }
    return "";
}

} // namespace plugkit
