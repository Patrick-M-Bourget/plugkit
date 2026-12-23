#!/usr/bin/env python3
"""Turn --verify-editors captures into a searchable, offline parameter index."""

import argparse
import csv
from html import escape
import json
from pathlib import Path


COLUMNS = ("Plugin", "Host name", "ID", "Default", "Unit", "Automation", "Direct study")


def load(folder):
    files = sorted(folder.glob("*-parameters.json"))
    if not files:
        raise ValueError(f"No *-parameters.json captures in {folder}")
    rows = []
    for path in files:
        product = path.name.removesuffix("-parameters.json")
        entries = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(entries, list) or not entries:
            raise ValueError(f"{path}: expected a non-empty parameter list")
        ids, links = set(), set()
        for param in entries:
            key = param["id"]
            if param["product"] != product or not key or key in ids or not param["name"]:
                raise ValueError(f"{path}: wrong product, missing name or duplicate ID at {key!r}")
            ids.add(key)
            studies = []
            for study in param["studies"]:
                label = study["id"]
                if not label or label in links or not isinstance(study["inverted"], bool):
                    raise ValueError(f"{path}: missing or ambiguous study {label!r}")
                links.add(label)
                studies.append(label + (" (inverted)" if study["inverted"] else ""))
            if not isinstance(param["automatable"], bool):
                raise ValueError(f"{path}: invalid automation flag at {key!r}")
            rows.append((product, param["name"], key, param["defaultText"], param["unit"],
                         "Yes" if param["automatable"] else "No", ", ".join(studies)))
    return rows


def render(rows):
    products = sorted({row[0] for row in rows})
    options = "".join(f"<option>{escape(p)}</option>" for p in products)
    headings = "".join(f"<th>{name}</th>" for name in COLUMNS)
    body = "\n".join("<tr>" + "".join(f"<td>{escape(value)}</td>" for value in row) + "</tr>" for row in rows)
    return """<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>PlugKit · Parameter inventory</title>
<style>
body{background:#101113;color:#f0ede7;font:15px/1.55 system-ui;margin:32px auto;max-width:1200px;padding:0 22px}
h1{font-size:28px;margin-bottom:2px}p{max-width:78ch;color:#c3c6cb}
input,select{padding:10px 12px;color:inherit;background:#202126;border:1px solid #666;border-radius:6px;font:inherit;max-width:100%}
header{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin:1em 0}
input{width:320px}table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}
th,td{text-align:left;padding:8px;border-bottom:1px solid #333}
th{background:#202126;position:sticky;top:0;color:#a8e6d6}
div{overflow:auto;max-height:68vh}
</style><h1>Parameter inventory</h1>
<p>Defaults use the host’s display text. Direct studies show explicit Gallery mappings.
A blank cell can indicate a control using the processor directly, a custom conversion or an independent example.
The host list excludes temporary listening and editor preferences.</p>
<header><select aria-label="Plugin"><option value="">All plugins</option>""" + options + """</select>
<input type="search" placeholder="Search names, IDs and studies" aria-label="Filter parameters">
<output aria-live="polite"></output></header>
<div><table><thead><tr>""" + headings + "</tr></thead><tbody>" + body + """</tbody></table></div>
<script>
const filter = document.querySelector('input'), plugin = document.querySelector('select');
const rows = Array.from(document.querySelectorAll('tbody tr'));
function update() {
    let n = 0;
    const q = filter.value.trim().toLowerCase();
    for (const row of rows) {
        row.hidden = !!((plugin.value && row.cells[0].textContent !== plugin.value)
                       || !row.textContent.toLowerCase().includes(q));
        if (!row.hidden) n++;
    }
    document.querySelector('output').textContent = n + ' of ' + rows.length;
}
filter.oninput = plugin.onchange = update;
update();
</script></html>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    parser.add_argument("output", type=Path, help="Output filename without extension")
    parser.add_argument("--compare", type=Path, help="Require identical inventory in another capture folder")
    args = parser.parse_args()
    try:
        rows = load(args.captures)
        if args.compare and sorted(rows) != sorted(load(args.compare)):
            parser.error("Parameter inventories differ between captures")
    except (KeyError, TypeError, ValueError) as exc:
        parser.error(str(exc))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.with_suffix(".html").write_text(render(rows), encoding="utf-8")
    with args.output.with_suffix(".csv").open("w", encoding="utf-8-sig", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(COLUMNS)
        writer.writerows(rows)
    print(f"{len(rows)} parameters in {len({row[0] for row in rows})} products")


if __name__ == "__main__":
    main()
