#!/usr/bin/env bash
# Tests README.md's "Every header" against the headers plugkit ships: each header of plugkit-dsp, plugkit-ui and
# plugkit::test_support is listed there by its path under its module's include folder, in backticks, and every
# header listed there exists. An agent starting a plugin reads that list to find what plugkit offers.
# Run: scripts/check.sh hooks (by hand, or in a full check; never from a git hook).
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
index=$(awk '/^## Every header$/ { on = 1; next } on && /^## / { exit } on' "$root/README.md")
if [ -z "$index" ]; then
    echo "README.md: no \"Every header\" section" >&2
    exit 1
fi
failures=0
listed=$(printf '%s\n' "$index" | grep -oE '`[A-Za-z0-9_/]+\.h`' | tr -d '`' | sort -u)
for module in dsp/include/plugkit test-support/include/plugkit/test ui/plugkit/ui; do
    while IFS= read -r header; do
        rel=${header#"$root/$module/"}
        if ! printf '%s\n' "$listed" | grep -qxF "$rel"; then
            echo "README.md, \"Every header\": $module/$rel isn't listed; add it as \`$rel\` with a few words on what it offers" >&2
            failures=$((failures + 1))
        fi
    done < <(find "$root/$module" -name '*.h' -not -path '*/design-system/*' | sort)
done
while IFS= read -r rel; do
    [ -z "$rel" ] && continue
    found=0
    for module in dsp/include/plugkit test-support/include/plugkit/test ui/plugkit/ui; do
        [ -f "$root/$module/$rel" ] && found=1
    done
    if [ "$found" -eq 0 ]; then
        echo "README.md, \"Every header\": $rel is listed but no module has it" >&2
        failures=$((failures + 1))
    fi
done <<< "$listed"
if [ "$failures" -gt 0 ]; then
    exit 1
fi
echo "README.md lists every header plugkit ships, and no other"
