// Copied from eq1's plugin/staple/controls/ParseValue.cpp (eq1 at dbb1127); listed in eq1#231.

#include "ParseValue.h"
#include "plugkit/ui/KeyboardSlider.h"

#include <cmath>
#include <limits>

namespace staple
{

static std::optional<double> parseQuantity (const juce::String& text, const juce::String& unit, bool allowImplicitUnit)
{
    // A true minus sign (U+2212), as the editor writes one, is a minus.
    const auto t = text.trim().toLowerCase().replaceCharacter (',', '.').replaceCharacter (juce::juce_wchar (0x2212), '-');
    auto p = t.getCharPointer();

    // The number: an optional sign, digits, and at most one point with a digit after it.
    juce::String number;
    if (*p == '+' || *p == '-')
        number << *p++;
    bool digits = false, point = false;
    for (; ! p.isEmpty(); ++p)
    {
        if (juce::CharacterFunctions::isDigit (*p))
            digits = true;
        else if (*p == '.' && ! point)
            point = true;
        else
            break;
        number << *p;
    }
    if (! digits || number.endsWithChar ('.'))
        return std::nullopt;

    double value = number.getDoubleValue();
    const auto suffix = juce::String (p).trim();
    const auto base = unit.trim().toLowerCase();
    if (base.isEmpty() && ! allowImplicitUnit && suffix.isNotEmpty())
        return {};
    if (suffix.isEmpty() || suffix == base || (suffix == "hz" && base.isEmpty()) || (suffix == "db" && base.isEmpty()))
        return value;
    if ((suffix == "k" || suffix == "khz") && (base.isEmpty() || base == "hz"))
        return value * 1000.0;
    if (suffix == "s" && base == "ms")
        return value * 1000.0;
    if (suffix == "ms" && base == "s")
        return value / 1000.0;
    return std::nullopt;
}

std::optional<double> parseValue (const juce::String& text, const juce::String& unit)
{
    if (unit != ":1") return parseQuantity (text, unit, true);

    auto number = text.trim();
    if (number.endsWith (":1")) number = number.dropLastCharacters (2).trimEnd();
    if (number.equalsIgnoreCase ("inf") || number == juce::String::charToString (0x221e))
        return std::numeric_limits<double>::infinity();
    const auto ratio = parseQuantity (number, {}, false);
    if (! ratio || ! std::isfinite (*ratio) || *ratio <= 0) return {};
    return ratio;
}

void useUnitEntry (plugkit::ui::KeyboardSlider& dial, const juce::String& unit, const juce::String& alternate)
{
    if (unit == ":1")
    {
        dial.typedValueHint = [] { return "Try 4 or 4:1"; };
        dial.parseTypedValue = [&dial] (const juce::String& text) -> std::optional<double> {
            auto ratio = parseValue (text, ":1");
            if (ratio && std::isinf (*ratio) && ! std::isinf (dial.getMaximum())) return {};
            return ratio;
        };
        return;
    }
    dial.typedValueHint = [unit] {
        if (unit.isEmpty()) return juce::String ("Enter a number");
        if (unit == "ms" || unit == "s") return juce::String ("Use ms or s");
        if (unit == "Hz") return juce::String ("Use Hz or kHz");
        return "Enter " + unit;
    };
    dial.parseTypedValue = [unit, alternate] (const juce::String& text) -> std::optional<double> {
        auto value = parseQuantity (text, unit, false);
        if (! value && alternate.isNotEmpty())
            value = parseValue (text, alternate);
        if (! value || ! std::isfinite (*value) || ((unit == "ms" || unit == "s" || unit == "Hz") && *value < 0))
            return {};
        return value;
    };
}

void useSemitoneEntry (plugkit::ui::KeyboardSlider& dial)
{
    dial.typedValueHint = [] { return "Try +7 or +12"; };
    dial.parseTypedValue = [&dial] (const juce::String& text) -> std::optional<double> {
        const auto semitones = parseValue (text, "st");
        if (semitones && std::isfinite (*semitones))
            for (int i = juce::roundToInt (dial.getMinimum()); i <= juce::roundToInt (dial.getMaximum()); ++i)
                if (const auto interval = parseValue (dial.getTextFromValue (i), "st");
                    interval && juce::exactlyEqual (*semitones, *interval))
                    return static_cast<double> (i);
        return {};
    };
}

void useNoteEntry (plugkit::ui::KeyboardSlider& dial, int noteCount)
{
    dial.typedValueHint = [] { return "Try 1/8 or 1/4t"; };
    dial.parseTypedValue = [&dial, noteCount] (const juce::String& text) -> std::optional<double> {
        const auto current = plugkit::noteValueAt (juce::roundToInt (dial.getValue()), noteCount);
        if (const auto note = parseNoteValue (text, current))
            return static_cast<double> (plugkit::noteValueIndex (*note, noteCount));
        return {};
    };
}

void useDecayEntry (plugkit::ui::KeyboardSlider& dial)
{
    useUnitEntry (dial, "s");
    dial.parseTypedValue = [&dial, seconds = dial.parseTypedValue] (const juce::String& text) -> std::optional<double> {
        const auto word = text.trim().toLowerCase();
        if (word == "inf" || word == "infinite" || word == "infinity" || word == juce::String::charToString (0x221e))
            return dial.getMaximum();
        return seconds (text);
    };
}

namespace
{

std::optional<plugkit::NoteFeel> feelNamed (const juce::String& name)
{
    if (name.isEmpty())
        return std::nullopt;
    if (name == "d" || name == "." || name == "dotted")
        return plugkit::NoteFeel::dotted;
    if (name == "t" || name == "triplet")
        return plugkit::NoteFeel::triplet;
    if (name == "s" || name == "straight")
        return plugkit::NoteFeel::straight;
    return std::nullopt;
}

// The note whose length is quarters quarter notes with feel, if NoteValue has one.
std::optional<plugkit::NoteValue> noteOf (double quarters, plugkit::NoteFeel feel)
{
    for (const auto length : plugkit::noteLengths)
    {
        const plugkit::NoteValue value { length, feel };
        if (std::abs (plugkit::quarterNotes (value) - quarters) < 1.0e-9)
            return value;
    }
    return std::nullopt;
}

// Leading digits as a whole number, moving p past them; nothing when there are none.
std::optional<int> wholeNumber (juce::String::CharPointerType& p)
{
    int n = 0, count = 0;
    for (; juce::CharacterFunctions::isDigit (*p) && count < 6; ++p, ++count)
        n = n * 10 + static_cast<int> (*p - '0');
    return count > 0 && ! juce::CharacterFunctions::isDigit (*p) ? std::optional<int> (n) : std::nullopt;
}

} // namespace

std::optional<plugkit::NoteValue> parseNoteValue (const juce::String& text, std::optional<plugkit::NoteValue> current)
{
    const auto t = text.trim().toLowerCase();
    // A bare feel switches the current note's.
    if (const auto feel = feelNamed (t))
    {
        if (! current.has_value())
            return std::nullopt;
        return plugkit::NoteValue { current->length, *feel };
    }

    auto p = t.getCharPointer();
    const auto first = wholeNumber (p);
    if (! first.has_value() || *first == 0)
        return std::nullopt;
    double quarters = 0.0;
    auto rest = juce::String (p).trimStart();
    if (rest.startsWithChar ('/'))
    {
        auto q = rest.getCharPointer() + 1;
        const auto second = wholeNumber (q);
        if (! second.has_value() || *second == 0)
            return std::nullopt;
        quarters = 4.0 * *first / *second;
        rest = juce::String (q).trim();
    }
    else if (rest.startsWith ("bars") || rest.startsWith ("bar"))
    {
        quarters = 4.0 * *first;
        rest = rest.substring (rest.startsWith ("bars") ? 4 : 3).trim();
    }
    else
        return std::nullopt;

    if (rest.isNotEmpty())
    {
        // The typed feel on the typed length: "1/4d" is a dotted 1/4.
        const auto feel = feelNamed (rest);
        const auto length = noteOf (quarters, plugkit::NoteFeel::straight);
        if (! feel.has_value() || ! length.has_value())
            return std::nullopt;
        return plugkit::NoteValue { length->length, *feel };
    }
    // No feel typed: straight if there is such a note, else the dotted or triplet note of that length.
    for (const auto feel : plugkit::noteFeels)
        if (const auto value = noteOf (quarters, feel))
            return value;
    return std::nullopt;
}

} // namespace staple
