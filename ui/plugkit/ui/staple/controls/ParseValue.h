#pragma once

// Copied from eq1's plugin/staple/controls/ParseValue.h (eq1 at dbb1127); listed in eq1#231.

#include "plugkit/NoteValue.h"

#include <juce_core/juce_core.h>

#include <optional>

namespace plugkit::ui { class KeyboardSlider; }

namespace staple
{

// An empty unit accepts bare numbers only. The optional alternate
// label uses the same numeric scale (e.g. dBTP on Ceiling).
void useUnitEntry (plugkit::ui::KeyboardSlider&, const juce::String& unit, const juce::String& alternate = {});
// The positions on a pitch ring are choice indices. Type the displayed semitone interval.
void useSemitoneEntry (plugkit::ui::KeyboardSlider&);
void useNoteEntry (plugkit::ui::KeyboardSlider&, int noteCount);
void useDecayEntry (plugkit::ui::KeyboardSlider&);

// A value typed into a control, in the units of a parameter whose label is unit ("Hz", "dB", "ms", "s",
// "%" or none): a number, with an optional sign (a minus may be U+2212) and a comma or a point, then optionally a unit. "k" and
// "kHz" multiply by 1000 for frequencies or an unspecified unit; "s" typed for a parameter in ms, or "ms" for one in s, converts. Nothing when
// the text is anything else, so the caller can try the parameter's own text instead.
std::optional<double> parseValue (const juce::String& text, const juce::String& unit = {});

// A note value typed into a synced time or rate, as FabFilter Timeless reads one: a fraction of a whole note ("1/8",
// "3/16"), or bars ("1 bar", "2 bars", "4 bars", or "1/1", "2/1", "4/1"), optionally followed by "d" (dotted) or "t"
// (triplet); a fraction with no feel that is no straight note but is a dotted or triplet one reads as that ("3/16" is a
// dotted 1/8, "1/12" a 1/8 triplet, "3 bars" a dotted 2 bars). A bare "d" or "t" ("dotted", "triplet", or "s"/"straight") gives current with that
// feel, and nothing when there is no current. Nothing for anything else, or a length NoteValue doesn't have ("1/128",
// "5/16"), so the caller can try the parameter's own text instead.
std::optional<plugkit::NoteValue> parseNoteValue (const juce::String& text, std::optional<plugkit::NoteValue> current = {});

} // namespace staple
