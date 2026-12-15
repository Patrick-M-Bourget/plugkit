#!/usr/bin/env bash
# Checks the generated Staple token reference against Tokens.h. A token change
# must regenerate ui/plugkit/ui/staple/design-system/tokens.json.
# Run: scripts/check.sh hooks (by hand, or in a full check; never from a git hook).
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

if ! python3 "$root/scripts/tokens-json.py" --output "$tmp/tokens.json"; then
    exit 1
fi

if ! cmp -s "$root/ui/plugkit/ui/staple/design-system/tokens.json" "$tmp/tokens.json"; then
    echo "Staple tokens.json is out of date; run scripts/tokens-json.py" >&2
    diff -u "$root/ui/plugkit/ui/staple/design-system/tokens.json" "$tmp/tokens.json" >&2 || true
    exit 1
fi

echo "Staple tokens.json matches Tokens.h"
