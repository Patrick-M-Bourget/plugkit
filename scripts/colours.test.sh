#!/usr/bin/env bash
# Tests the design checks (scripts/check.sh design: colours, fonts, radii, copies and numbers) against scratch files in a throwaway plugin repo whose
# plugkit.conf sets PLUGIN_DIR=plugin and TOKENS_DIR=plugin/staple/, the check run from inside it: each hard-coded
# colour, font, corner radius, copied kit class or hand-written number under plugin/ must fail with its file and line, and the same spelling
# in plugin/staple/, or a value that isn't a literal, must pass.
# Run: scripts/check.sh hooks (by hand, or in a full check; never from a git hook).
# Copied from eq1's scripts/colours.test.sh (eq1 at dbb1127), adapted to run plugkit's check.sh in the plugin repo;
# listed in eq1#231.
set -uo pipefail
check=$(cd "$(dirname "$0")" && pwd)/check.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
failures=0

# A repo with one tracked file, plugin/<path>, holding the line; prints the check's output and returns its status.
run_check() {
    local path=$1 line=$2 repo
    repo=$(mktemp -d "$tmp/repo.XXXXXX")
    mkdir -p "$repo/$(dirname "plugin/$path")"
    printf 'PLUGIN_NAME=scratch\nPLUGIN_DIR=plugin\nTOKENS_DIR=plugin/staple/\n' > "$repo/plugkit.conf"
    printf '// scratch\n%s\n' "$line" > "$repo/plugin/$path"
    git -C "$repo" init -q
    git -C "$repo" add -A
    (cd "$repo" && "$check" design 2>&1)
}

fails() {
    local line=$1 out
    if out=$(run_check editor/Scratch.cpp "$line"); then
        echo "FAIL: passed on hard-coded colour: $line"
        failures=$((failures + 1))
    elif ! grep -q 'plugin/editor/Scratch.cpp:2:' <<< "$out"; then
        echo "FAIL: no file and line for: $line"
        printf '%s\n' "$out"
        failures=$((failures + 1))
    fi
}

passes() {
    local path=$1 line=$2 out
    if ! out=$(run_check "$path" "$line"); then
        echo "FAIL: flagged in plugin/$path: $line"
        printf '%s\n' "$out"
        failures=$((failures + 1))
    fi
}

fails 'auto c = juce::Colour (0xff102030);'
fails 'auto c = juce::Colour (0XFF102030);'
fails 'auto c = juce::Colour { 0xff102030 };'
fails 'auto c = juce::Colour (255, 255, 255);'
fails 'auto c = juce::Colour (0.5f, 0.5f, 0.5f, 1.0f);'
fails 'auto c = juce::Colour::fromFloatRGBA (0.5f, 0.5f, 0.5f, 1.0f);'
fails 'auto c = juce::Colour::fromString ("ff102030");'
fails 'auto c = juce::Colour::fromRGB (1, 2, 3);'
fails 'auto c = juce::Colour::fromRGBA (1, 2, 3, 4);'
fails 'auto c = juce::Colour::fromHSV (0.5f, 0.5f, 0.5f, 1.0f);'
fails 'auto c = juce::Colour::fromHSL (0.5f, 0.5f, 0.5f, 1.0f);'
fails 'auto c = juce::Colour::greyLevel (0.5f);'
fails 'g.setColour (juce::Colours::white);'
fails 'g.fillAll (juce::Colours::transparentBlack);'
fails 'inline const juce::Colour ice { 0xFF9CD9FF };'
fails 'const auto c = juce::Colour { 0x7f102030 }.withAlpha (0.5f);'
fails 'g.setColour (colour::curveMainHalo.withMultipliedAlpha (alpha));'
fails 'g.setColour (staple::tokens::colour::structureLit);'
fails 'g.fillAll (colours::refinedFaceMid);'
fails 'g.setColour (colour::hoverCardLine);'
fails 'constexpr float hoverGlowAlpha = 0.75f;'
fails 'const auto readoutFontSize = 15.0f;'
fails 'g.setFont (13.0f);'
passes editor/Scratch.cpp 'g.setColour (staple::LookAndFeel::accent (*this, colour::curveMain));'
passes editor/Scratch.cpp 'g.setColour (ink.withAlpha (colour::curveMainHalo.getFloatAlpha()));'
passes editor/Scratch.cpp 'g.setColour (colour::curveMainOff);'
passes editor/Scratch.cpp 'g.setColour (colour::dynRange.withMultipliedAlpha (alpha));'
passes editor/Scratch.cpp 'g.setColour (staple::tokens::band[0]);'
passes editor/Scratch.cpp 'constexpr float hoverGlowAlpha = staple::tokens::knob::refined::hoverGlowAlpha;'
passes editor/Scratch.cpp 'const auto readoutFontSize = size::fs2;'
fails 'g.setFont (juce::Font (juce::FontOptions (14.0f)));'
fails 'g.setFont (juce::FontOptions (14.0f));'
fails 'g.setFont (staple::font (20.0f, staple::Weight::semiBold));'
fails 'g.setFont (staple::labelFont().withHeight (14.0f));'
fails 'auto t = juce::Typeface::createSystemTypefaceFor (data, size);'
fails 'g.fillRoundedRectangle (bounds, 10.0f);'
fails 'g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);'
fails 'slab.addRoundedRectangle (bounds, 6);'
fails 'class Knob final : public juce::Slider'
fails 'g.setFont (font (14.0f));'
fails 'g.setFont (staple::capsLabelFont().withPointHeight (11.0f));'
fails 'g.drawRoundedRectangle (bounds, 5.0f, size::line);'
fails 'struct PillButton : juce::Button'
fails 'class Knob final : public staple::KnobTooltip'
fails 'return juce::String (ms / 1000.0, 2) + " s";'
fails 'return "x" + juce::String (plain, 1);'
fails 'value << "  Q " << juce::String (band.q, 2);'
fails 'return juce::String (std::pow (base, double { v }), 2);'
fails 'auto t = juce::String::formatted ("%.1f dB", db);'
fails 'auto t = juce::String (db).toDecimalStringWithSignificantFigures (db, 3);'
fails 'std::snprintf (buffer, sizeof (buffer), "%.2f", v);'
fails 'auto t = std::to_string (v);'
fails 'auto t = std::format ("{:.1f} dB", db);'
fails 'return juce::String (gain, 2, true);'

passes staple/Tokens.h 'inline const juce::Colour ink { 0xff102030 };'
passes staple/Tokens.h 'inline const juce::Colour grey = juce::Colour::greyLevel (0.5f);'
passes editor/Scratch.cpp 'g.setColour (staple::ink.withAlpha (0.5f));'
passes editor/Scratch.cpp 'setColour (0x1000280, staple::ink);'
passes editor/Scratch.cpp 'juce::Colour c;'
passes editor/Scratch.cpp 'g.setFont (staple::font (size::fs3, staple::Weight::medium));'
passes editor/Scratch.cpp 'juce::Font capsFont() { return staple::capsLabelFont(); }'
passes editor/Scratch.cpp 'auto row = bounds.withHeight (20.0f);'
passes editor/Scratch.cpp 'area.setHeight (24);'
passes editor/Scratch.cpp 'g.fillRoundedRectangle (bounds, size::r3);'
passes editor/Scratch.cpp 'g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2.0f, 1.0f);'
passes editor/Scratch.cpp 'g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 2.0f).withCentre (c), layout::lineRadius);'
passes editor/Scratch.cpp 'class Body final : public juce::Component'
passes editor/Scratch.cpp 'class Knob final : public staple::Knob'
passes editor/Scratch.cpp 'g.setFont (font (size::fs2));'
passes editor/Scratch.cpp 'class Knob;'
passes editor/Scratch.cpp 'class KnobPanel final : public juce::Component'
passes editor/Scratch.cpp 'class GlobalBypassFade final : public plugkit::ui::GlobalBypassFade'
passes editor/Notes.md 'class Knob final : public juce::Slider'
passes editor/Scratch.cpp 'return plugkit::ui::ValueText::time (ms);'
passes editor/Scratch.cpp 'auto t = juce::String (count);'
passes editor/Scratch.cpp 'auto t = juce::String ("Auto");'
passes editor/Scratch.cpp '.withStringFromValueFunction ([] (float value, int) { return juce::String (value, 2); })'
passes editor/Scratch.cpp 'auto t = labelString (v, 2);'
passes editor/Scratch.cpp 'std::formatter<int> formatter;'
passes staple/Tokens.h 'constexpr float lineRadius = 1.0f; // g.fillRoundedRectangle (r, 1.0f);'

[ "$failures" = 0 ] && echo "Design checks: every hard-coded colour, font, radius, kit copy and hand-written number caught, tokens and non-literals pass"
exit $((failures > 0))
