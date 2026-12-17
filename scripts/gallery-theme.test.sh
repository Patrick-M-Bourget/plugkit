#!/usr/bin/env bash
# Check shared painters even if a particular popup or path isn't visible in Gallery.
set -eu
cd "$(dirname "$0")/.."
raw='(^|[^A-Za-z0-9_])Colour *[({] *[0-9.]|Colour::(from[A-Za-z]+|greyLevel) *\(|Colours::|(^|[^A-Za-z0-9_])Colour[^;]*[({=] *0[xX][0-9A-Fa-f]{6}'
fixed='\.setColour *\( *([a-zA-Z]+::)*colour::(curveMain|structureLit|structureLine|refinedRing|refinedFace)'
# The token catalogue deliberately demonstrates the unmodified palette.
matches=$(
    {
        git grep -nE "$raw|$fixed" -- ui/plugkit/ui "gallery/*Preview.h" ':!ui/plugkit/ui/staple/Tokens.h' || test "$?" = 1
        sed '/^\/\/ Tokens /,/^void iconsPage /s/.*//' gallery/Pages.cpp |
            grep -nE "$raw|$fixed" | sed 's|^|gallery/Pages.cpp:|'
    } | grep -v 'Colours::transparentBlack' || true
)
if [ -n "$matches" ]; then
    printf '%s\n' "$matches" "Use theme roles for decoration and tokens for semantic colours. See docs/COMPONENTS.md." >&2
    exit 1
fi
