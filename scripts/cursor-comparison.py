#!/usr/bin/env python3
"""Generate the offline app cursor comparison from the current map and Git history."""

import argparse
from base64 import b64encode
from functools import cache
from html import escape
import json
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CURSORS = Path("assets/cursors")
TOOL_CATALOGUE = "crates/pictura-script/src/tool_catalogue/entries.rs"
LEGACY_BASE = "e9f9e77081bbed15e72f831e916613ef72c4081a"
DEFAULT_HOTSPOT = (12, 12)
CURSOR_SIZE = 32
LEGACY_CURSOR_SIZE = 24

# Application-supplied hotspots for IDs outside the Rust tool catalogue.
SPECIAL_HOTSPOTS = {
    "cursor.busy": (2, 2),
    "cursor.moveSelection": (2, 2),
    "cursor.pinAdd": (4, 20),
    "cursor.pointingHand": (9, 2),
    "cursor.straighten": (8, 8),
    "cursor.typeOnPath": (10, 9),
    "cursor.workspace": (2, 2),
}

# The old Qt shapes and their equivalent CSS cursor keywords.
NATIVE_CURSORS = {
    "cursor.busy": ("BusyCursor", "progress"),
    "cursor.closedHand": ("ClosedHandCursor", "grabbing"),
    "cursor.crosshair": ("CrossCursor", "crosshair"),
    "cursor.forbidden": ("ForbiddenCursor", "not-allowed"),
    "cursor.moveAnyDirection": ("SizeAllCursor", "move"),
    "cursor.openHand": ("OpenHandCursor", "grab"),
    "cursor.pointingHand": ("PointingHandCursor", "pointer"),
    "cursor.resizeDownLeft": ("SizeBDiagCursor", "nesw-resize"),
    "cursor.resizeDownRight": ("SizeFDiagCursor", "nwse-resize"),
    "cursor.resizeHorizontal": ("SizeHorCursor", "ew-resize"),
    "cursor.resizeVertical": ("SizeVerCursor", "ns-resize"),
    "cursor.splitHorizontal": ("SplitHCursor", "col-resize"),
    "cursor.splitVertical": ("SplitVCursor", "row-resize"),
    "cursor.wait": ("WaitCursor", "wait"),
    "tool.crop": ("CrossCursor", "crosshair"),
}


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])


def tool_hotspots(source):
    return {
        name: (int(x), int(y))
        for name, x, y in re.findall(
            r'name: "([^"]+)"[^\n]*?hotspot: \((\d+), (\d+)\)', source
        )
    }


def hotspot(cursor_id, tools):
    if cursor_id.startswith("tool."):
        tool = cursor_id.split(".")[1]
        return tools.get(tool, DEFAULT_HOTSPOT)
    return SPECIAL_HOTSPOTS.get(cursor_id, DEFAULT_HOTSPOT)


def translated_svg(svg, offset):
    if offset == [0, 0]:
        return svg
    x, y = offset
    opening = svg.index(b">") + 1
    closing = svg.rindex(b"</svg>")
    translation = f'<g transform="translate({x} {y})">'.encode()
    return svg[:opening] + translation + svg[opening:closing] + b"</g>" + svg[closing:]


@cache
def raster(svg, dpr, canvas_size):
    size = str(canvas_size * dpr)
    png = subprocess.run(
        ["rsvg-convert", "-w", size, "-h", size],
        input=svg,
        stdout=subprocess.PIPE,
        check=True,
    ).stdout
    return "data:image/png;base64," + b64encode(png).decode("ascii")


def previews(svg, x=0, y=0, *, canvas_size=CURSOR_SIZE, hover=False, mark=True):
    cells = []
    hover_url = raster(svg, 1, canvas_size) if hover else None
    cursor = f' style="cursor:url({hover_url}) {x} {y}, auto"' if hover_url else ""
    marker = '<span class="hotspot"></span>' if mark else ""
    for dpr in (1, 2):
        data = raster(svg, dpr, canvas_size)
        for tone in ("light", "dark"):
            cells.append(
                f'<td class="preview {tone}"{cursor}><figure style="--x:{x};--y:{y};--canvas-size:{canvas_size}">'
                f'<img src="{data}" alt="" loading="lazy">{marker}</figure></td>'
            )
    return "".join(cells)


def row_label(name, description, details, tags):
    return (
        f'<th scope="row"><code>{escape(name)}</code><p>{escape(description)}</p>'
        f'<small>{escape(details)}</small><small class="tags">{escape(tags)}</small></th>'
    )


def binding_rows(bindings, assets, previous, old_tools, current_tools):
    rows = []
    for cursor_id, binding in sorted(bindings.items()):
        glyph = binding["glyph"]
        x, y = hotspot(cursor_id, current_tools)
        offset = binding.get("offset", [0, 0])
        description = binding["description"]
        tags = " · ".join(binding["tags"])
        shape, css = NATIVE_CURSORS.get(cursor_id, ("", ""))
        native = bool(shape) and (cursor_id not in previous or cursor_id == "tool.crop")
        if native:
            before = (
                f'<td colspan="4" class="native"><div class="native-target" style="cursor:{css}">'
                f'<code>Qt::{escape(shape)}</code><small>Hover to preview the native equivalent</small>'
                '</div></td>'
            )
        elif cursor_id in previous:
            before = previews(
                previous[cursor_id], *hotspot(cursor_id, old_tools), canvas_size=LEGACY_CURSOR_SIZE
            )
        else:
            before = '<td colspan="4" class="native"><small>Available binding</small></td>'

        after = translated_svg(assets[glyph], offset)
        searchable = escape(f"{cursor_id} {glyph} {description} {tags} {shape}", quote=True)
        details = f"{glyph} · hotspot {x}, {y} · offset {offset[0]}, {offset[1]}"
        label = row_label(cursor_id, description, details, tags)
        rows.append(
            f'<tr data-native="{str(native).lower()}" data-search="{searchable}">'
            + label + before + previews(after, x, y, hover=True) + "</tr>"
        )
    return rows


def glyph_rows(bindings, glyphs, assets):
    assignments = {}
    for cursor_id, binding in sorted(bindings.items()):
        assignments.setdefault(binding["glyph"], []).append(cursor_id)

    rows = []
    for glyph, info in glyphs.items():
        description = info["description"]
        tags = " · ".join(info["tags"])
        uses = ", ".join(assignments.get(glyph, [])) or "Available for mapping"
        label = row_label(glyph, description, uses, tags)
        searchable = escape(f"{glyph} {description} {tags} {uses}", quote=True)
        rows.append(
            f'<tr data-search="{searchable}">'
            + label + previews(assets[glyph], mark=False) + "</tr>"
        )
    return rows


def comparison_page(rows, library_rows):
    return r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Kooka Pictura cursor comparison</title>
<style>
:root { color-scheme: dark; font: 14px system-ui, sans-serif; --pixel: 2.75px; }
body { margin: 0; background: #222426; color: #e8ebee; }
header { padding: 18px 22px; background: #282b2e; border-bottom: 1px solid #44494d; }
h1 { margin: 0 0 10px; font-size: 19px; }
.controls { display: flex; flex-wrap: wrap; align-items: center; gap: 12px; }
.scroll { overflow: auto; }
table { border-collapse: collapse; width: 100%; }
th, td { padding: 6px; border-bottom: 1px solid #44494d; }
thead { background: #2c3033; }
thead tr:first-child th { padding-top: 10px; }
tbody th { text-align: left; min-width: 250px; max-width: 350px; padding-left: 12px; }
tbody p { margin: 5px 0; font-weight: normal; }
td { text-align: center; }
.light { background: repeating-conic-gradient(#e9ecee 0% 25%, #f6f7f8 0% 50%) 0 0/14px 14px; }
.dark { background: #35393c; }
.native { background: #2b2e31; }
.native-target { display: grid; min-height: calc(32 * var(--pixel)); align-content: center; }
figure { --preview: calc(var(--canvas-size) * var(--pixel));
         margin: auto; width: var(--preview); height: var(--preview); position: relative; }
figure img { width: 100%; height: 100%; image-rendering: pixelated; }
small { display: block; margin-top: 4px; color: #b7c1c6; font-weight: normal; }
.tags { color: #9fb3bb; }
.hotspot { display: none; position: absolute; width: 7px; height: 7px; border: 1px solid #e54338;
           outline: 1px solid #fff; border-radius: 50%; left: calc(var(--x)*var(--pixel));
           top: calc(var(--y)*var(--pixel)); transform: translate(-50%,-50%); pointer-events: none; }
body.show-hotspots .hotspot { display: block; }
[hidden] { display: none; }
</style>
</head>
<body class="show-hotspots">
<header>
<h1>Kooka Pictura cursor comparison</h1>
<div class="controls">
<input id="filter" type="search" aria-label="Filter cursor IDs, glyphs, and tags" placeholder="Filter IDs, glyphs, or tags">
<label>Show <select id="scope"><option value="all">All mapped cursors</option><option value="native">Converted native states</option><option value="library">All library glyphs</option></select></label>
<label><input id="hotspots" type="checkbox" checked> Show click hotspots</label>
<span id="count" aria-live="polite"></span>
</div>
<small>Hover over a current preview to try the mapped cursor. Previous Qt states use the browser's system equivalent on hover.</small>
</header>
<div class="scroll" id="app-cursors"><table>
<thead>
<tr><th rowspan="3" scope="col">Cursor binding</th><th colspan="4" scope="colgroup">Previous app cursor · 24×24</th><th colspan="4" scope="colgroup">Current app cursor · 32×32</th></tr>
<tr><th colspan="2" scope="colgroup">1× DPR</th><th colspan="2" scope="colgroup">2× DPR</th><th colspan="2" scope="colgroup">1× DPR</th><th colspan="2" scope="colgroup">2× DPR</th></tr>
<tr><th scope="col">Light</th><th scope="col">Dark</th><th scope="col">Light</th><th scope="col">Dark</th><th scope="col">Light</th><th scope="col">Dark</th><th scope="col">Light</th><th scope="col">Dark</th></tr>
</thead>
<tbody>
"""+'\n'.join(rows)+"""
</tbody></table></div>
<div class="scroll" id="glyph-library" hidden><table>
<thead>
<tr><th rowspan="2" scope="col">Library glyph</th><th colspan="2" scope="colgroup">1× DPR</th><th colspan="2" scope="colgroup">2× DPR</th></tr>
<tr><th scope="col">Light</th><th scope="col">Dark</th><th scope="col">Light</th><th scope="col">Dark</th></tr>
</thead>
<tbody>
"""+'\n'.join(library_rows)+r"""
</tbody></table></div>
<script>
const app = document.querySelector('#app-cursors');
const library = document.querySelector('#glyph-library');
const filter = document.querySelector('#filter');
const scope = document.querySelector('#scope');
const count = document.querySelector('#count');
function updateRows() {
  const tokens = filter.value.trim().toLowerCase().split(/\s+/);
  const isLibrary = scope.value === 'library';
  app.hidden = isLibrary;
  library.hidden = !isLibrary;
  const rows = (isLibrary ? library : app).querySelectorAll('tbody tr');
  let shown = 0;
  for (const row of rows) {
    const matchesText = tokens.every((token) => row.dataset.search.toLowerCase().includes(token));
    row.hidden = !matchesText || (scope.value === 'native' && row.dataset.native !== 'true');
    if (!row.hidden) shown += 1;
  }
  count.textContent = shown + ' of ' + rows.length;
}
filter.addEventListener('input', updateRows);
scope.addEventListener('change', updateRows);
document.querySelector('#hotspots').addEventListener('change', (event) => {
  document.body.classList.toggle('show-hotspots', event.target.checked);
});
updateRows();
</script>
</body>
</html>
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", default=LEGACY_BASE, help="Git revision with the legacy cursor SVGs")
    parser.add_argument(
        "--output", type=Path, default=ROOT / "reference-fixtures/cursor-comparison.html",
        help="destination HTML file (default: reference-fixtures/cursor-comparison.html)",
    )
    args = parser.parse_args()
    if not shutil.which("rsvg-convert"):
        parser.error("rsvg-convert is required to rasterize the cursor previews")

    try:
        base = git("rev-parse", "--verify", "--end-of-options", args.base + "^{commit}").decode().strip()
        paths = git("ls-tree", "-r", "--name-only", base, "--", CURSORS.as_posix()).decode().splitlines()
        legacy = [Path(path) for path in paths
                  if Path(path).parent == CURSORS and path.endswith(".svg")]
        if not legacy:
            parser.error(f"{args.base} has no legacy cursor assets under {CURSORS}")
        previous = {path.stem: git("show", f"{base}:{path.as_posix()}") for path in legacy}
        old_tools = tool_hotspots(git("show", f"{base}:{TOOL_CATALOGUE}").decode("utf-8"))
    except subprocess.CalledProcessError:
        parser.error(f"Cannot read the legacy cursor baseline {args.base}. Fetch it or select another --base.")

    catalog = json.loads((ROOT / CURSORS / "map.json").read_text(encoding="utf-8"))
    bindings = catalog["bindings"]
    glyphs = catalog["glyphs"]
    assets = {path.name: path.read_bytes() for path in (ROOT / CURSORS / "glyphs").glob("*.svg")}
    current_tools = tool_hotspots((ROOT / TOOL_CATALOGUE).read_text(encoding="utf-8"))
    rows = binding_rows(bindings, assets, previous, old_tools, current_tools)
    library_rows = glyph_rows(bindings, glyphs, assets)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(comparison_page(rows, library_rows), encoding="utf-8")
    print(f"Wrote {args.output} with {len(rows)} bindings and {len(library_rows)} glyphs.")


if __name__ == "__main__":
    main()
