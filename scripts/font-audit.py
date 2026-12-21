#!/usr/bin/env python3
"""Find local font sizes in PlugKit and optional plugin editor source trees.

Run from PlugKit with: python3 scripts/font-audit.py ../{eq1,reverb1,delay1,comp1,gate1,limiter1,noise1}/plugin
"""
import argparse
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[1]
TOKENS = ROOT / "ui/plugkit/ui/staple/Tokens.h"
# Preserve line numbers while ignoring comments and strings.
SKIP = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"', re.S)
# Match a size argument including arithmetic, but stop before a weight, tracking,
# or rectangle operation. Ignore setFont(font(...)), the inner font is checked.
SIZE = re.compile(
    r'\b(?:font|Font|FontOptions|setFont(?![^;{}]*?\b(?:font|Font|FontOptions)\s*[(\{])'
    r'|withPointHeight|setPointHeight)\s*[({]\s*'
    r'(?P<expr>(?:[^,();{}]|\([^()]*\))*)'
)
NUMBER = re.compile(r'(?<![\w.])(?:\d+(?:\.\d*)?|\.\d+)[fF]?\b')
LOCAL_SIZE = re.compile(r'\b(?:numberSize|fontSize|fontHeight|labelSize|textSize|valueSize)\s*=\s*([^;,}\n]+)')


def uses_literal(expression):
    # In a conditional the width breakpoint is geometry. Check both size choices.
    return NUMBER.search(expression.partition("?")[2] if "?" in expression else expression)


def violations(source):
    code = SKIP.sub(lambda m: " " + "\n" * m[0].count("\n"), source)
    locations = set()
    for match in SIZE.finditer(code):
        expr = match["expr"].strip()
        if uses_literal(expr):
            locations.add(match.start())
        # Follow a simple local size passed to font(), e.g. a width-based choice.
        elif expr.isidentifier():
            definition = re.search(r'\b(?:const|constexpr)\s+(?:auto|float|double|int)\s+'
                                   + re.escape(expr) + r'\s*=\s*([^;]+);', code)
            if definition and uses_literal(definition[1]):
                locations.add(definition.start())
    for match in LOCAL_SIZE.finditer(code):
        if any(float(n.rstrip("fF")) > 0 for n in NUMBER.findall(match[1])):
            locations.add(match.start())
    return sorted({code.count("\n", 0, pos) + 1 for pos in locations})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editors", nargs="*", type=Path, help="Additional plugin source directories")
    errors = 0
    for directory in [ROOT / "ui/plugkit/ui", ROOT / "gallery", ROOT / "template/plugin", *parser.parse_args().editors]:
        files = sorted(path for path in directory.rglob("*")
                       if path.suffix in {".cpp", ".h", ".hpp", ".mm"} and path.resolve() != TOKENS)
        if not files:
            parser.error(f"No C++ sources found in {directory}")
        count = 0
        for path in files:
            source = path.read_text(encoding="utf-8")
            for line in violations(source):
                print(f"{path}:{line}: use a typography token: {source.splitlines()[line-1].strip()}", file=sys.stderr)
                count += 1
        print(f"{directory}: {len(files)} files, {count} hardcoded font sizes")
        errors += count
    return int(errors > 0)


if __name__ == "__main__":
    sys.exit(main())
