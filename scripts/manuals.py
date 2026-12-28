"""Check PlugKit's reader guides and optionally publish a portable offline edition."""
import argparse
from html import escape
from pathlib import Path
import re
import shutil

ROOT = Path(__file__).resolve().parents[1] / "docs" / "manuals"
PRODUCTS = ("eq1", "comp1", "gate1", "limiter1", "delay1", "reverb1", "noise1")
SECTIONS = ["Quick start", "Signal flow", "Controls", "Workflows", "Troubleshooting", "Reference"]
STYLE = """
*{box-sizing:border-box} body{margin:0;background:#101114;color:#eeebe5;font:17px/1.65 system-ui,sans-serif}
main,nav{max-width:990px;margin:auto;padding:1.5rem 5%} nav{display:flex;gap:1rem;flex-wrap:wrap;font-size:.92rem;border-bottom:1px solid #34353a}
a{color:#94ddd2;text-underline-offset:4px} nav a{text-decoration:none} a:hover,a:focus{text-decoration:underline}
h1,h2,h3{line-height:1.25;letter-spacing:-.025em} h1{font-size:2.4em;margin:.5em 0} h2{margin:2em 0 .65em;border-top:1px solid #34353a;padding-top:1em}
h3{margin:1.6em 0 .4em} img{max-width:100%;border-radius:12px} li{margin:.45em 0}
table{width:100%;border-collapse:collapse;font-size:.93em;display:block;overflow:auto}
th,td{text-align:left;vertical-align:top;padding:.65em;border-bottom:1px solid #393b41}
th{color:#94ddd2} tr:nth-child(even){background:#191a1e} code{overflow-wrap:anywhere}
@media print{body,th,a{background:white;color:black}nav{display:none}tr,img{break-inside:avoid}h2,h3{break-after:avoid}table{overflow:visible}}
"""

def read_guides():
    pages = {}
    for slug in ("README", "shared", *PRODUCTS):
        text = (ROOT / (slug + ".md")).read_text(encoding="utf-8")
        if slug in PRODUCTS:
            if re.findall(r"^## (.+)$", text, re.M) != SECTIONS:
                raise ValueError(f"Check section order in {slug}")
            for link in (f"images/{slug}.png", "shared.md"):
                if f"]({link})" not in text or f"]({slug}.md)" not in pages["README"]:
                    raise ValueError(f"Missing link for {slug} or {link}")
        for link in re.findall(r"\]\(([^)]+)\)", text):
            if not (ROOT / link.split("#")[0]).is_file():
                raise ValueError(f"Broken local link in {slug}: {link}")
        pages[slug] = text
    return pages

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--optional", action="store_true")
    parser.add_argument("--html-only", action="store_true", help="Images are already staged by the Gallery build")
    args = parser.parse_args()
    pages = read_guides()
    print(f"Checked {len(pages)} guides")
    if not args.output:
        return
    try:
        import markdown
    except ImportError:
        if args.optional:
            print("Using bundled Markdown guides")
            return
        raise SystemExit("Install Markdown 3.9 to render the HTML edition")
    args.output.mkdir(parents=True, exist_ok=True)
    if not args.html_only:
        shutil.copytree(ROOT / "images", args.output / "images", dirs_exist_ok=True)
    nav = "".join(f'<a href="{slug}.html">{escape(text.splitlines()[0][2:])}</a>' for slug, text in pages.items())
    for slug, text in pages.items():
        title = escape(text.splitlines()[0][2:])
        body = markdown.markdown(text, extensions=["tables", "toc", "sane_lists"])
        body = body.replace('.md"', '.html"')
        if slug in PRODUCTS:
            jumps = ' · '.join(f'<a href="#{key}">{name}</a>' for key, name in re.findall(r'<h2 id="([^"]+)">([^<]+)</h2>', body))
            body = body.replace('</h1>', '</h1><p>' + jumps + '</p>', 1)
        html = (f'<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
                f'<title>{title} | PlugKit</title><style>{STYLE}</style></head><body><nav>{nav}</nav><main>{body}</main></body></html>')
        (args.output / (slug + ".html")).write_text(html, encoding="utf-8")

if __name__ == "__main__":
    main()
