#!/usr/bin/env bash
# Check shared painters even if a particular popup or path isn't visible in Gallery.
set -eu
cd "$(dirname "$0")/.."
# shellcheck source=theme-patterns.sh
source scripts/theme-patterns.sh
pattern="$raw_colour|$fixed_decoration|$local_style"
# ProductPalette defines experimental swatches. ComponentPages demonstrates raw tokens.
matches=$(
    {
        git grep -nE "$pattern" -- ui/plugkit/ui template/plugin 'gallery/*.h' 'gallery/*.cpp' \
            ':!ui/plugkit/ui/staple/Tokens.h' ':!gallery/ProductPalette.h' ':!gallery/ComponentPages.cpp' || test "$?" = 1
        sed '/^\/\/ Tokens /,/^void iconsPage /s/.*//' gallery/ComponentPages.cpp |
            grep -nE "$pattern" | sed 's|^|gallery/ComponentPages.cpp:|'
    } | grep -v 'Colours::transparentBlack' || true
)
if [ -n "$matches" ]; then
    printf '%s\n' "$matches" "Use theme roles for decoration and tokens for semantic colours. See docs/COMPONENTS.md." >&2
    exit 1
fi
