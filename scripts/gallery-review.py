#!/usr/bin/env python3
"""Build a portable comparison of two scale-1 Gallery renders, without third-party packages."""
import argparse
import base64
import html
from pathlib import Path
import struct
import zlib


def read_png(path):
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        raise ValueError(f"{path} is not a PNG")
    width, height = struct.unpack(">II", data[16:24])
    pos = 8
    seen_data = False
    while pos + 12 <= len(data):
        size, tag = struct.unpack(">I4s", data[pos:pos+8])
        end = pos + 12 + size
        if end > len(data) or zlib.crc32(data[pos+4:end-4]) != int.from_bytes(data[end-4:end], "big"):
            raise ValueError(f"Corrupt PNG chunk in {path}")
        seen_data |= tag == b"IDAT"
        if tag == b"IEND" and seen_data and width and height:
            return data, width, height
        pos = end
    raise ValueError(f"Incomplete PNG in {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--strict-size", action="store_true", help="Fail when page dimensions change")
    args = parser.parse_args()
    products = ["eq1", "gate1", "limiter1", "reverb1", "delay1", "comp1", "noise1"]
    required = set(products + ["footer", "icons", "knobs", "meters", "switches", "tokens", "tooltips"])
    for directory in [args.before, args.after]:
        required.update(f.stem.removesuffix("-hover").removesuffix("-disabled") for f in directory.glob("*.png"))
    required.discard("editor")  # Consolidated into footer.
    pages = products + sorted(required.difference(products))
    options = []
    panels = []
    failures = []
    sizes = 0
    for page in pages:
        for suffix in ["", "-hover", "-disabled"]:
            key = page + suffix
            images = []
            for directory in [args.before, args.after]:
                path = directory / (key + ".png")
                if not path.exists() and directory == args.before:
                    images.append(None)
                    continue
                try:
                    images.append(read_png(path))
                except (OSError, ValueError) as exc:
                    failures.append(str(exc))
                    images.append(None)
            old, new = images
            if new is None:
                continue
            if new[1] != 1080:
                failures.append(f"{key} is {new[1]} px wide. Render at scale 1.")
            change = "New" if old is None else "Same" if old == new else "Changed"
            if old and old[1:] != new[1:]:
                change = "Resized"
                sizes += 1
            options.append(f"<option>{html.escape(key)} · {change}</option>")
            columns = []
            for title, item in zip(["Before", "After"], images):
                if item:
                    data, w, h = item
                    src = base64.b64encode(data).decode("ascii")
                    columns.append(f'<article><h2>{title} · {w} × {h}</h2><img alt="{title}" src="data:image/png;base64,{src}"></article>')
                else:
                    columns.append("<article>No baseline</article>")
            panels.append("<section hidden>" + "".join(columns) + "</section>")
    if failures:
        raise SystemExit("\n".join(failures))
    page = """<!doctype html><html lang="en"><meta charset="utf-8">
<title>PlugKit Gallery review</title><style>
body{margin:0;background:#101112;color:#ddd;font:15px system-ui}header{padding:16px;position:sticky;top:0;background:#202123}
select,button{font:inherit;background:#303135;color:#fff;padding:6px 10px;border:1px solid #555;border-radius:6px}
section:not([hidden]){display:grid;grid-template-columns:1fr 1fr;gap:12px}article{min-width:0}h2{font-size:14px;padding-left:14px}
img{width:100%}body.zoom img{width:auto}body.zoom section{width:fit-content}
</style><header><b>PlugKit Gallery</b> <select aria-label="Study">""" + "".join(options) + """</select>
<button id="zoom">Fit / actual size</button> &nbsp; Animated signals may differ.</header>""" + "".join(panels) + """
<script>
const select=document.querySelector('select'), panels=document.querySelectorAll('section');
function show(){panels.forEach((p,i)=>p.hidden=i!==select.selectedIndex);scrollTo(0,0)}
select.onchange=show;document.querySelector('#zoom').onclick=()=>document.body.classList.toggle('zoom');show()
</script></html>"""
    args.report.write_text(page, encoding="utf-8")
    print(f"Verified {len(options)} captures, {sizes} changed dimensions")
    if args.strict_size and sizes:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
