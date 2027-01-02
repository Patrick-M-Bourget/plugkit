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

# A namespace containing another supported type can hide an unparsed double.
# Exercise multiple double declarations and the existing constexpr alias syntax.
if ! python3 - "$root" "$tmp" <<'PYTEST'
import json
from pathlib import Path
import subprocess
import sys

root, tmp = map(Path, sys.argv[1:])
source = (root / "ui/plugkit/ui/staple/Tokens.h").read_text(encoding="utf-8")
end = "} // namespace staple::tokens"
if source.count(end) != 1:
    raise SystemExit("Cannot locate the end of Staple's token namespace")
probe = """namespace generatorProbe
{
    constexpr int marker = 7;
    constexpr double decimal = 0.125, alias = decimal;
} // namespace generatorProbe
"""
header, output = tmp / "Tokens-probe.h", tmp / "tokens-probe.json"
header.write_text(source.replace(end, probe + end), encoding="utf-8")
subprocess.run([sys.executable, str(root / "scripts/tokens-json.py"),
                "--header", str(header), "--output", str(output)], check=True)
tokens = json.loads(output.read_text(encoding="utf-8"))["namespaces"]["generatorProbe"]["tokens"]
actual = {token["name"]: token["value"] for token in tokens}
if actual != {"marker": 7, "decimal": 0.125, "alias": 0.125}:
    raise SystemExit(f"Incorrect constexpr double token coverage: {actual}")
PYTEST
then
    exit 1
fi

echo "Staple tokens.json matches Tokens.h (including constexpr double)"
