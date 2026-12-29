#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/Editor.cpp" <<'CPP'
// font (12.0f)
label.setFont (staple::font (size::fs2).withExtraKerningFactor (0.05f));
font (diameter * tokens::knob::refined::wheelValue, Weight::semiBold);
font (width < 40 ? size::fs4 : size::dialValue);
const auto title = "font (8)";
CPP
python3 scripts/font-audit.py "$tmp"
cat >> "$tmp/Editor.cpp" <<'CPP'
g.setFont (staple::font (11, Weight::medium));
font (size::fs3 - 1.0f);
const float chosen = width < 40 ? 13.0f : 15.0f;
g.setFont (font (chosen));
static constexpr float numberSize = 24.0f;
juce::FontOptions { 13.0f };
CPP
if python3 scripts/font-audit.py "$tmp" > "$tmp/report" 2>&1; then
    echo "Hardcoded font sizes were accepted" >&2
    exit 1
fi
for line in 6 7 8 10 11; do
    grep -q "Editor.cpp:$line:" "$tmp/report" || { cat "$tmp/report" >&2; exit 1; }
done
