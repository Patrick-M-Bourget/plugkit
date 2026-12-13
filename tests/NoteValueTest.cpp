// What NoteValue and Transport give a synced time: each note value's length in quarter notes, seconds and samples at
// 60, 120 and 174 BPM and every sample rate a plugin runs at, dotted and triplet included, against values worked out
// by hand; and the Transport's 120 BPM fallback when the host gives no tempo.

#include "plugkit/NoteValue.h"
#include "plugkit/Transport.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <iterator>
#include <string>
#include <type_traits>

using namespace plugkit;
using Catch::Matchers::WithinRel;

namespace
{
// The lengths of each note value in quarter notes, worked out by hand: a whole note is a bar of 4/4.
struct Expected
{
    NoteLength length;
    double straight, dotted, triplet;
};

constexpr Expected byHand[] = {
    { NoteLength::sixtyFourth, 0.0625, 0.09375, 0.041666666666666667 },
    { NoteLength::thirtySecond, 0.125, 0.1875, 0.083333333333333333 },
    { NoteLength::sixteenth, 0.25, 0.375, 0.16666666666666667 },
    { NoteLength::eighth, 0.5, 0.75, 0.33333333333333333 },
    { NoteLength::quarter, 1.0, 1.5, 0.66666666666666667 },
    { NoteLength::half, 2.0, 3.0, 1.3333333333333333 },
    { NoteLength::bar, 4.0, 6.0, 2.6666666666666667 },
    { NoteLength::twoBars, 8.0, 12.0, 5.3333333333333333 },
    { NoteLength::fourBars, 16.0, 24.0, 10.666666666666667 },
};

double byHandQuarterNotes (const Expected& row, NoteFeel feel)
{
    switch (feel)
    {
        case NoteFeel::straight: return row.straight;
        case NoteFeel::dotted: return row.dotted;
        case NoteFeel::triplet: return row.triplet;
    }
    return 0.0;
}
} // namespace

TEST_CASE ("NoteValue: every length and feel in quarter notes, as worked out by hand")
{
    REQUIRE (std::size (byHand) == noteLengths.size());
    for (std::size_t i = 0; i < noteLengths.size(); ++i)
    {
        CHECK (byHand[i].length == noteLengths[i]);
        for (const NoteFeel feel : noteFeels)
            CHECK_THAT (quarterNotes (NoteValue { noteLengths[i], feel }), WithinRel (byHandQuarterNotes (byHand[i], feel), 1.0e-15));
    }
}

TEST_CASE ("NoteValue: seconds at 60, 120 and 174 BPM, as worked out by hand")
{
    // A quarter note lasts 1 s at 60 BPM, 0.5 s at 120 and 60 / 174 s at 174.
    CHECK_THAT (noteSeconds ({ NoteLength::quarter, NoteFeel::straight }, 60.0), WithinRel (1.0, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::quarter, NoteFeel::straight }, 120.0), WithinRel (0.5, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::quarter, NoteFeel::straight }, 174.0), WithinRel (0.34482758620689655, 1.0e-15));

    CHECK_THAT (noteSeconds ({ NoteLength::eighth, NoteFeel::dotted }, 120.0), WithinRel (0.375, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::sixteenth, NoteFeel::triplet }, 174.0), WithinRel (0.057471264367816092, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::fourBars, NoteFeel::straight }, 60.0), WithinRel (16.0, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::fourBars, NoteFeel::dotted }, 174.0), WithinRel (8.2758620689655172, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::sixtyFourth, NoteFeel::triplet }, 120.0), WithinRel (0.020833333333333333, 1.0e-15));
    CHECK_THAT (noteSeconds ({ NoteLength::half, NoteFeel::triplet }, 60.0), WithinRel (1.3333333333333333, 1.0e-15));

    const double bpm = GENERATE (60.0, 120.0, 174.0);
    for (const Expected& row : byHand)
        for (const NoteFeel feel : noteFeels)
            CHECK_THAT (noteSeconds ({ row.length, feel }, bpm), WithinRel (byHandQuarterNotes (row, feel) * 60.0 / bpm, 1.0e-15));
}

TEST_CASE ("NoteValue: samples at every sample rate, as worked out by hand")
{
    // At 120 BPM a dotted 1/8 is 0.375 s; at 174 BPM a 1/16 triplet is 10 / 174 s.
    CHECK_THAT (noteSamples ({ NoteLength::eighth, NoteFeel::dotted }, 120.0, 44100.0), WithinRel (16537.5, 1.0e-15));
    CHECK_THAT (noteSamples ({ NoteLength::eighth, NoteFeel::dotted }, 120.0, 48000.0), WithinRel (18000.0, 1.0e-15));
    CHECK_THAT (noteSamples ({ NoteLength::eighth, NoteFeel::dotted }, 120.0, 192000.0), WithinRel (72000.0, 1.0e-15));
    CHECK_THAT (noteSamples ({ NoteLength::sixteenth, NoteFeel::triplet }, 174.0, 44100.0), WithinRel (2534.4827586206897, 1.0e-14));
    CHECK_THAT (noteSamples ({ NoteLength::sixteenth, NoteFeel::triplet }, 174.0, 96000.0), WithinRel (5517.2413793103448, 1.0e-14));
    CHECK_THAT (noteSamples ({ NoteLength::quarter, NoteFeel::straight }, 60.0, 88200.0), WithinRel (88200.0, 1.0e-15));
    CHECK_THAT (noteSamples ({ NoteLength::fourBars, NoteFeel::straight }, 60.0, 192000.0), WithinRel (3072000.0, 1.0e-15));
    CHECK_THAT (noteSamples ({ NoteLength::bar, NoteFeel::triplet }, 120.0, 176400.0), WithinRel (235200.0, 1.0e-14));

    const double sampleRate = GENERATE (44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    const double bpm = GENERATE (60.0, 120.0, 174.0);
    for (const Expected& row : byHand)
        for (const NoteFeel feel : noteFeels)
            CHECK_THAT (noteSamples ({ row.length, feel }, bpm, sampleRate),
                        WithinRel (byHandQuarterNotes (row, feel) * 60.0 / bpm * sampleRate, 1.0e-14));
}

TEST_CASE ("NoteValue: one LFO cycle a note")
{
    CHECK_THAT (noteHz ({ NoteLength::quarter, NoteFeel::straight }, 120.0), WithinRel (2.0, 1.0e-15));
    CHECK_THAT (noteHz ({ NoteLength::bar, NoteFeel::straight }, 60.0), WithinRel (0.25, 1.0e-15));
    CHECK_THAT (noteHz ({ NoteLength::eighth, NoteFeel::triplet }, 120.0), WithinRel (6.0, 1.0e-15));
}

TEST_CASE ("NoteValue: names for a choice parameter")
{
    CHECK (std::string (noteLengthName (NoteLength::sixtyFourth)) == "1/64");
    CHECK (std::string (noteLengthName (NoteLength::quarter)) == "1/4");
    CHECK (std::string (noteLengthName (NoteLength::bar)) == "1 bar");
    CHECK (std::string (noteLengthName (NoteLength::fourBars)) == "4 bars");
    CHECK (std::string (noteFeelName (NoteFeel::straight)).empty());
    CHECK (std::string (noteFeelName (NoteFeel::dotted)) == "dotted");
    CHECK (std::string (noteFeelName (NoteFeel::triplet)) == "triplet");
}

TEST_CASE ("NoteValue: lengths and feels keep their order, which a choice parameter stores")
{
    for (std::size_t i = 0; i < noteLengths.size(); ++i)
        CHECK (static_cast<std::size_t> (noteLengths[i]) == i);
    for (std::size_t i = 0; i < noteFeels.size(); ++i)
        CHECK (static_cast<std::size_t> (noteFeels[i]) == i);
    for (std::size_t i = 1; i < noteLengths.size(); ++i)
        CHECK (quarterNotes (noteLengths[i]) == 2.0 * quarterNotes (noteLengths[i - 1]));
}

TEST_CASE ("Transport: with no tempo from the host, 120 BPM, and it says so")
{
    Transport transport;
    CHECK (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 120.0);
    CHECK (transport.tempo() == fallbackBpm);
    CHECK (transport.secondsPerQuarterNote() == 0.5);
    CHECK_FALSE (transport.isPlaying());

    // A tempo that isn't positive is no tempo.
    transport.bpm = 0.0;
    CHECK (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 120.0);
    transport.bpm = -90.0;
    CHECK (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 120.0);

    transport.bpm = 174.0;
    CHECK_FALSE (transport.usesFallbackTempo());
    CHECK (transport.tempo() == 174.0);
    CHECK_THAT (noteSeconds ({ NoteLength::quarter, NoteFeel::straight }, transport.tempo()), WithinRel (transport.secondsPerQuarterNote(), 1.0e-15));
}

TEST_CASE ("Transport: empty until set, and a plain value to copy onto the audio thread")
{
    const Transport transport;
    CHECK_FALSE (transport.bpm.has_value());
    CHECK_FALSE (transport.ppqPosition.has_value());
    CHECK_FALSE (transport.ppqBarStart.has_value());
    CHECK_FALSE (transport.timeSignature.has_value());
    CHECK_FALSE (transport.timeInSamples.has_value());
    CHECK_FALSE (transport.playing.has_value());
    CHECK_FALSE (transport.looping.has_value());
    CHECK_FALSE (transport.loop.has_value());
    STATIC_CHECK (std::is_trivially_copyable_v<Transport>);
    STATIC_CHECK (std::is_trivially_destructible_v<Transport>);
}

TEST_CASE ("A Note Value list's index is 3 times length plus feel, held to the plugin's own list")
{
    using plugkit::NoteFeel;
    using plugkit::NoteLength;
    CHECK (plugkit::noteValueAt (0, 24) == plugkit::NoteValue { NoteLength::sixtyFourth, NoteFeel::straight });
    CHECK (plugkit::noteValueAt (13, 24) == plugkit::NoteValue { NoteLength::quarter, NoteFeel::dotted });
    CHECK (plugkit::noteValueAt (17, 18) == plugkit::NoteValue { NoteLength::half, NoteFeel::triplet });
    // Past either end of the list: its first or last value.
    CHECK (plugkit::noteValueAt (-1, 18) == plugkit::NoteValue { NoteLength::sixtyFourth, NoteFeel::straight });
    CHECK (plugkit::noteValueAt (18, 18) == plugkit::NoteValue { NoteLength::half, NoteFeel::triplet });
    CHECK (plugkit::noteValueAt (99, 99) == plugkit::NoteValue { NoteLength::fourBars, NoteFeel::triplet });

    for (int index = 0; index < 27; ++index)
        CHECK (plugkit::noteValueIndex (plugkit::noteValueAt (index, 27), 27) == index);
    CHECK (plugkit::noteValueIndex ({ NoteLength::fourBars, NoteFeel::straight }, 18) == 17);
}
