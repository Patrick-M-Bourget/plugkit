#!/usr/bin/env python3
"""Generate Staple's design-system token data from the shipping C++ header."""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
DEFAULT_HEADER = ROOT / "ui/plugkit/ui/staple/Tokens.h"
TOKENS_JSON = ROOT / "ui/plugkit/ui/staple/design-system/tokens.json"
ROOT_NAMESPACE = "staple::tokens"

# The JSON predates this generator and uses one explicit spelling that is not
# produced by the general camelCase-to-kebab-case rule below.
NAME_MAP = {"bg0": "bg-0"}

# These older, reader-friendly collections stay available at the same paths.
# The complete per-namespace view below is generated from every supported
# declaration in Tokens.h. Entries absent from that header (for example the
# plugin-specific panel padding) keep their authored value and usage.
LEGACY_SOURCES = {
    "space-window": ("layout", "outerPadding"),
    "space-menu-pad": ("layout", "menuPadding"),
    "space-popover-below": ("popover", "gapBelow"),
    "space-popover-above": ("popover", "gapAbove"),
    "space-ring-offset": ("knob", "ringOffset"),
    "r-1": ("size", "r1"),
    "r-2": ("size", "r2"),
    "r-3": ("size", "r3"),
    "shadow-1": ("shadow", "shadow1"),
    "shadow-2": ("shadow", "shadow2"),
    "knob-hero": ("knob", "hero"),
    "knob-large": ("knob", "gain"),
    "knob-medium": ("knob", "frequency"),
    "knob-small": ("knob", "small"),
    "icon-grid": ("size", "iconGrid"),
    "control-height": ("footer", "itemHeight"),
    "icon-button": ("slideOut", "buttonHeight"),
    "menu-item": ("layout", "menuItemHeight"),
    "ring-lane": ("knob", "ringLane"),
}


def kebab(name: str) -> str:
    if name in NAME_MAP:
        return NAME_MAP[name]
    name = re.sub(r"([a-z0-9])([A-Z])", r"\1-\2", name)
    name = re.sub(r"([A-Za-z])([0-9])", r"\1-\2", name)
    return name.lower()


def comment_before(lines: list[str], index: int) -> str:
    """Return the closest contiguous // comment block above a declaration."""
    words: list[str] = []
    cursor = index - 1
    saw_comment = False
    while cursor >= 0:
        line = lines[cursor].strip()
        if line.startswith("//"):
            words.append(line[2:].strip())
            saw_comment = True
        elif not line and saw_comment:
            pass
        else:
            break
        cursor -= 1
    return " ".join(reversed(words)).strip()


def trailing_comment(line: str) -> str:
    return line.split("//", 1)[1].strip() if "//" in line else ""


def parse_number(expression: str, namespace: str, known: dict[tuple[str, str], int | float]) -> int | float:
    expression = expression.strip()
    if re.fullmatch(r"-?\d+", expression):
        return int(expression)
    if re.fullmatch(r"-?(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?[fF]?", expression):
        return float(expression.rstrip("fF"))

    # Tokens.h has one constexpr alias (knob::strokesScaleAbove = gain).
    # Resolve simple identifiers in this namespace or its parents; fail loudly
    # if a future declaration adds a more complex expression.
    if re.fullmatch(r"[A-Za-z_]\w*", expression):
        scopes = namespace.split(".")
        for end in range(len(scopes), 0, -1):
            candidate = (".".join(scopes[:end]), expression)
            if candidate in known:
                return known[candidate]
    raise ValueError(f"unsupported constexpr value {expression!r} in namespace {namespace}")


def colour_value(hex_value: str) -> str:
    value = int(hex_value, 16)
    alpha = (value >> 24) & 0xFF
    red = (value >> 16) & 0xFF
    green = (value >> 8) & 0xFF
    blue = value & 0xFF
    if alpha == 0xFF:
        return f"#{red:02x}{green:02x}{blue:02x}"
    opacity = f"{alpha / 255:.6f}".rstrip("0").rstrip(".")
    return f"rgba({red},{green},{blue},{opacity})"


def parse_header(header: Path) -> tuple[dict[str, dict], dict[tuple[str, str], int | float]]:
    lines = header.read_text(encoding="utf-8").splitlines()
    groups: dict[str, dict] = {}
    known: dict[tuple[str, str], int | float] = {}
    colour_values: dict[str, str] = {}
    namespace_stack: list[str] = []

    for index, original in enumerate(lines):
        stripped = original.strip()
        namespace = re.fullmatch(r"namespace\s+([A-Za-z_]\w*(?:::\w+)*)", stripped)
        if namespace:
            raw_name = namespace.group(1)
            if raw_name == ROOT_NAMESPACE:
                namespace_stack.append("")
            else:
                parent = namespace_stack[-1] if namespace_stack else ""
                name = raw_name.replace("::", ".")
                full_name = f"{parent}.{name}" if parent else name
                namespace_stack.append(full_name)
                groups.setdefault(full_name, {"description": comment_before(lines, index), "tokens": []})
            continue

        if re.match(r"}\s*//\s*namespace(?:\s|$)", stripped):
            if namespace_stack:
                namespace_stack.pop()
            continue

        if not namespace_stack:
            continue
        active = namespace_stack[-1]
        if not active:
            continue

        code = original.split("//", 1)[0].strip()
        group = groups[active]
        usage = trailing_comment(original) or comment_before(lines, index) or group["description"]

        if active == "colour" and "juce::Colour" in code:
            for match in re.finditer(r"([A-Za-z_]\w*)\s*\{\s*(0x[0-9A-Fa-f]{8})\s*\}", code):
                name = kebab(match.group(1))
                value = colour_value(match.group(2))
                colour_values[match.group(1)] = value
                group["tokens"].append({"name": name, "value": value, "usage": usage})
            continue

        alias = re.search(r"juce::Colour\s+(\w+)\s*=\s*colour::(\w+)\s*;", code)
        if alias:
            source_name, target_name = alias.groups()
            value = colour_values.get(target_name)
            if value is None:
                raise ValueError(f"unresolved colour alias {target_name!r} at {header}:{index + 1}")
            group["tokens"].append({"name": kebab(source_name), "value": value, "usage": usage})
            continue

        declaration = re.match(r"constexpr\s+(?:float|double|int)\s+(.+);", code)
        if declaration:
            for part in re.split(r",\s*(?=[A-Za-z_]\w*\s*=)", declaration.group(1)):
                item = re.fullmatch(r"\s*([A-Za-z_]\w*)\s*=\s*(.*?)\s*", part)
                if not item:
                    raise ValueError(f"unsupported constexpr declaration at {header}:{index + 1}: {part}")
                cpp_name, expression = item.groups()
                number = parse_number(expression, active, known)
                known[(active, cpp_name)] = number
                group["tokens"].append({"name": kebab(cpp_name), "value": number, "usage": usage})

        if active == "shadow":
            shadow = re.search(
                r"juce::DropShadow\s+(\w+)\s*\{\s*colour::shadow\.withAlpha\s*\(([^)]+)\),\s*(\d+),\s*\{\s*(-?\d+),\s*(-?\d+)\s*\}\s*\}",
                code,
            )
            if shadow:
                cpp_name, alpha, blur, x, y = shadow.groups()
                opacity = float(alpha.strip().rstrip("fF"))
                alpha_text = f"{opacity:.6f}".rstrip("0").rstrip(".")
                value = f"{x} {y}px {blur}px rgba(0,0,0,{alpha_text})"
                group["tokens"].append({"name": kebab(cpp_name), "value": value, "usage": usage})

    # The two shared band palettes are arrays outside a namespace. Add them to
    # colour, the group they are part of in the shipping UI.
    colour_group = groups.get("colour")
    if colour_group is None:
        raise ValueError(f"{header} has no staple::tokens::colour namespace")
    source = header.read_text(encoding="utf-8")
    palette_usage = ""
    for cpp_name, prefix in (("band", "band"), ("bandBypassed", "band-bypassed")):
        array = re.search(rf"inline const juce::Colour {cpp_name}\[24\]\s*=\s*\{{(.*?)\}};", source, re.S)
        if not array:
            raise ValueError(f"{header} has no 24-colour {cpp_name} palette")
        usage = comment_before(lines, source[: array.start()].count("\n")) or palette_usage
        if cpp_name == "band":
            palette_usage = usage
        values = re.findall(r"juce::Colour\s*\(\s*(0x[0-9A-Fa-f]{8})\s*\)", array.group(1))
        if len(values) != 24:
            raise ValueError(f"expected 24 colours in {cpp_name}, found {len(values)}")
        colour_group["tokens"].extend(
            {"name": f"{prefix}-{slot:02}", "value": colour_value(value), "usage": usage}
            for slot, value in enumerate(values, 1)
        )

    empty = [name for name, group in groups.items() if not group["tokens"]]
    if empty:
        raise ValueError("no supported tokens found in namespace(s): " + ", ".join(empty))
    return groups, known


def number_with_px(value: int | float) -> str:
    return f"{value:g}px"


def generate(header: Path) -> dict:
    data = json.loads(TOKENS_JSON.read_text(encoding="utf-8"))
    namespaces, known = parse_header(header)

    old_usages = {}
    for category in ("color", "spacing", "radius", "shadow", "size"):
        for token in data.get(category, {}).get("tokens", []):
            if "name" in token and token.get("usage"):
                old_usages.setdefault(token["name"], token["usage"])
    for group in namespaces.values():
        for token in group["tokens"]:
            if token["name"] in old_usages:
                token["usage"] = old_usages[token["name"]]

    # Keep the established color.tokens interface while deriving every value
    # from the shipping header and preserving the authored explanations.
    data["color"]["tokens"] = [dict(token) for token in namespaces["colour"]["tokens"]]

    # Keep the published typography examples aligned with the shipping scale.
    type_sizes = {
        "wordmark": "fs5", "title": "fs5", "body": "fs4", "section": "fs3",
        "control": "fs3", "label": "fs2", "caption": "fs1",
    }
    for group in data["type"]["groups"]:
        for style in group["styles"]:
            if style["name"] in type_sizes:
                style["fontSize"] = number_with_px(known[("size", type_sizes[style["name"]])])
            if style["name"] == "wordmark":
                style["fontWeight"] = 600  # HeaderBar::wordmarkFont uses Manrope SemiBold.

    value_by_name = {
        token["name"]: token["value"]
        for group in namespaces.values()
        for token in group["tokens"]
    }
    for category in ("spacing", "radius", "shadow", "size"):
        for token in data[category].get("tokens", []):
            source = LEGACY_SOURCES.get(token["name"])
            if source:
                source_group, source_name = source
                if source_group == "shadow":
                    token["value"] = value_by_name[token["name"]]
                else:
                    value = known[(source_group, source_name)]
                    token["value"] = number_with_px(value)
            elif token["name"] in value_by_name and category == "shadow":
                token["value"] = value_by_name[token["name"]]

    data["meta"]["paths"]["code"] = ["ui/plugkit/ui/staple/Tokens.h"]
    data["meta"]["synced"] = "generated by scripts/tokens-json.py from Tokens.h"
    data["namespaces"] = namespaces
    return data


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--header", type=Path, default=DEFAULT_HEADER, help="Tokens.h to read")
    parser.add_argument("--output", type=Path, default=TOKENS_JSON, help="JSON file to write")
    args = parser.parse_args()
    try:
        result = generate(args.header)
        args.output.write_text(json.dumps(result, indent=1, ensure_ascii=True) + "\n", encoding="utf-8")
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"tokens-json.py: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
