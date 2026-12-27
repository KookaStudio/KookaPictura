#!/usr/bin/env python3
"""Generate offline icon comparison HTML from project SVG data."""

import argparse
from base64 import b64encode
import html
import json
import os
import re
from pathlib import Path

from icon_catalog import APP_MAP, icon_asset, load_map

ROOT = Path(__file__).resolve().parents[1]


def self_check():
    assert html.escape('<x&"') == '&lt;x&amp;&quot;'
    assert safe_relative('pngf2/example.png') == 'pngf2/example.png'
    assert safe_relative('../../etc/passwd') is None
    assert safe_relative('/tmp/example.png') is None
    assert svg_markup('<svg xmlns="x"><path d="M0 0"/></svg>') == '<svg xmlns="x"><path d="M0 0"/></svg>'
    assert svg_markup('<svg><script>alert(1)</script></svg>') == ''
    preview = glyph_preview('<svg data-pictura-preserve-paint="true"><path fill="#000000"/></svg>')
    assert 'fixed-paint' in preview and '--art-light' in preview
    ramp = '<svg><stop stop-color="currentColor"/><rect fill="url(#map-ramp)"/></svg>'
    assert catalog_style(ramp) == " mono"
    assert catalog_style(ramp.replace("currentColor", "#fff")) == ""
    assert catalog_style('<svg><path fill="#000" stroke="currentColor"/></svg>') == ""
    assert catalog_style('<svg><path stroke="rgb(220,42,42)"/></svg>') == ""
    return True


def safe_relative(value):
    path = Path(value)
    if path.is_absolute() or '..' in path.parts:
        return None
    return path.as_posix()


def svg_markup(source):
    source = re.sub(r"^\s*(?:(?:<!--.*?-->|<\?xml.*?\?>)\s*)+", "", source, flags=re.S)
    if '<script' in source.lower() or '<foreignobject' in source.lower():
        return ''
    if not re.match(r'^\s*<svg[\s>]', source):
        return ''
    return source


def glyph_preview(source):
    markup = svg_markup(source)
    if not markup:
        return '<span class="absent">No reference</span>'
    if 'data-pictura-preserve-paint="true"' in markup:
        dark = b64encode(markup.replace("currentColor", "#fff").encode("utf-8")).decode("ascii")
        light = b64encode(markup.replace("currentColor", "#2b2b2b").encode("utf-8")).decode("ascii")
        return (
            '<span class="glyph fixed-paint" aria-hidden="true" '
            f'style="--art:url(data:image/svg+xml;base64,{dark});'
            f'--art-light:url(data:image/svg+xml;base64,{light})"></span>'
        )
    svg_data = b64encode(markup.encode("utf-8")).decode("ascii")
    return (
        '<span class="glyph" aria-hidden="true" '
        f'style="--art:url(data:image/svg+xml;base64,{svg_data})"></span>'
    )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--self-check', action='store_true')
    parser.add_argument('--output', type=Path, default=ROOT / 'icon-review.html')
    parser.add_argument('--local', type=Path, help='local-only Photoshop PNG mapping JSON')
    parser.add_argument('--photoshop-map', type=Path, help=argparse.SUPPRESS)
    parser.add_argument('--photoshop-output', type=Path)
    args = parser.parse_args()
    if args.self_check:
        self_check()
        print('icon comparison self-check passed')
        return
    local_map = args.local or args.photoshop_map
    if local_map:
        if not args.photoshop_output:
            parser.error('--photoshop-output is required with --local')
        render_photoshop(local_map, args.photoshop_output)
    else:
        render_app(args.output)


def current_rows(manifest):
    rows = []
    entries = manifest["bindings"]
    for ident, binding in sorted(entries.items()):
        glyph = binding["glyph"]
        metadata = manifest["glyphs"][glyph]
        source = metadata["source"]
        asset = (ROOT / icon_asset(ident, entries)).read_text(encoding="utf-8")
        search = " ".join((ident, glyph, source, metadata["description"], *metadata["tags"]))
        row = (
            f'<tr data-search="{attr(search.lower())}"><td><code>{html.escape(ident)}</code></td>'
            f'<td class="svg">{glyph_preview(asset)}'
            f'<img class="light-master" src="assets/light/{attr(entries[ident]["asset"])}" alt=""></td>'
            f'<td>{html.escape(metadata["description"])} '
            f'<small><a href="sol-icon-catalog.html#{attr(glyph)}">{html.escape(glyph)}</a></small></td>'
            f'<td>{html.escape(source)} · {html.escape(metadata["license"])}</td></tr>'
        )
        rows.append(row)
    return rows


def render_app(output):
    manifest = load_map(ROOT / APP_MAP)
    rows = current_rows(manifest)
    document = comparison_page("Pictura icon review", f"{len(rows)} app icons",
                               rows, "app", "sol-icon-catalog.html")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(document, encoding="utf-8")
    render_catalog(manifest, output.with_name("sol-icon-catalog.html"), output.name)


def catalog_style(source):
    # A local paint server references an ID. Its stops determine the colour.
    authored = re.search(r"""\b(?:fill|stroke|stop-color)\s*(?:=\s*["']|:)\s*(?:#|rgba?\()""", source, re.I)
    return "" if authored else " mono"


def render_catalog(manifest, output, app_review):
    bindings = {}
    for icon_id, record in sorted(manifest["bindings"].items()):
        bindings.setdefault(record["glyph"], []).append(icon_id)
    rows = []
    for glyph, metadata in sorted(manifest["glyphs"].items()):
        file = ROOT / "assets" / metadata["path"]
        mapped = bindings.get(glyph, [])
        description = metadata["description"]
        provenance = f'{metadata["source"]} · {metadata["license"]}'
        tags = ", ".join(metadata["tags"])
        names = ", ".join(mapped)
        kind = "mapped" if mapped else "available"
        search = f"{glyph} {description} {tags} {provenance} {names}"
        url = attr(Path(os.path.relpath(file, output.parent)).as_posix())
        light_url = attr(Path(os.path.relpath(ROOT / "assets/light" / metadata["path"], output.parent)).as_posix())
        style = catalog_style(file.read_text(encoding="utf-8"))
        target = html.escape(names) if mapped else '<span class="absent">Available</span>'
        rows.append(
            f'<tr id="{attr(glyph)}" data-kind="{kind}" data-search="{attr(search.lower())}">'
            f'<td><code>{html.escape(glyph)}</code></td>'
            f'<td><a href="{url}"><img class="catalog-glyph{style}" src="{url}" data-light="{light_url}" data-dark="{url}" '
            f'alt="{attr(glyph)}" loading="lazy"></a></td>'
            f'<td>{html.escape(description)}<small>{html.escape(tags)}</small></td>'
            f'<td>{target}<small>{html.escape(provenance)}</small></td></tr>'
        )
    meta = f"{len(rows)} glyphs · {len(bindings)} mapped"
    document = comparison_page("Sol icon catalog", meta, rows, "catalog", app_review)
    output.write_text(document, encoding="utf-8")


def render_photoshop(mapping, output):
    data = json.loads(mapping.read_text())
    entries = load_map(ROOT / APP_MAP)['bindings']
    rows = []
    for ident in sorted(entries):
        path = ROOT / icon_asset(ident, entries)
        match = data.get('entries', {}).get(ident)
        confidence = match.get('confidence', 'high') if isinstance(match, dict) else 'high'
        dark_png = match.get('dark') if isinstance(match, dict) else None
        png = match.get('light') if isinstance(match, dict) else None
        if not png and isinstance(match, dict):
            png = match.get('png') or match.get('path') or dark_png
        elif not isinstance(match, dict):
            png = match
        png = png if isinstance(png, str) and Path(png).is_absolute() else safe_relative(png) if isinstance(png, str) else None
        img = ''
        link = ''
        if png:
            absolute = Path(png).resolve() if Path(png).is_absolute() else (mapping.parent / png).resolve()
            uri = absolute.as_uri()
            dark_uri = ''
            if dark_png:
                dark_path = Path(dark_png).resolve() if Path(dark_png).is_absolute() else (mapping.parent / dark_png).resolve()
                dark_uri = dark_path.as_uri()
            img = (
                f'<a href="{attr(dark_uri or uri)}"><img class="ps" loading="lazy" '
                f'data-light="{attr(uri)}" data-dark="{attr(dark_uri)}" '
                f'src="{attr(dark_uri or uri)}" alt="CS6 {attr(ident)}"></a>'
            )
            link = f'<a href="{html.escape(uri, quote=True)}">{html.escape(Path(png).name)}</a>'
        current = glyph_preview(path.read_text())
        img = img or '<span class="absent">No reference</span>'
        status = html.escape(confidence.capitalize()) if png else 'Absent'
        rows.append(
            f'<tr data-search="{attr(ident.lower())}"><td><code>{html.escape(ident)}</code></td>'
            f'<td class="svg">{current}</td>'
            f'<td>{img}<small>{link}</small></td><td>{status}</td></tr>'
        )
    meta = f'{len(rows)} Pictura icons | local CS6 PNG links'
    document = comparison_page('Photoshop CS6 icon comparison', meta, rows, 'photoshop')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(document, encoding="utf-8")


def attr(value):
    return html.escape(value, quote=True)


def comparison_page(title, meta, rows, mode, related=None):
    licenses = ''
    controls = (
        '<input id="q" type="search" aria-label="Filter icons" placeholder="Filter icons">'
        '<label>Size <select id="size"><option>16</option><option>20</option>'
        '<option selected>24</option></select></label>'
        '<label><input id="lite" type="checkbox"> Light surface</label>'
    )
    if mode == "photoshop":
        headings = "<th>ID</th><th>Pictura</th><th>CS6 PNG</th><th>Match</th>"
    elif mode == "catalog":
        controls += (
            '<label>Usage <select id="kind"><option value="all">All glyphs</option>'
            '<option value="mapped">Mapped to app</option>'
            '<option value="available">Available</option></select></label>'
        )
        headings = "<th>Catalog ID</th><th>Artwork</th><th>Description</th><th>Bindings and provenance</th>"
    else:
        headings = "<th>ID</th><th>Pictura</th><th>Glyph</th><th>Provenance</th>"
    if mode != "photoshop":
        licenses = '<a href="LICENSES/Kooka-Pictura-Icons-MIT.txt">Pictura icon MIT</a>'
    if related:
        label = 'App icon comparison' if mode == 'catalog' else 'Sol icon catalog'
        controls += f'<a href="{attr(related)}">{label}</a>'
    return f'''<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<title>{html.escape(title)}</title>
<style>
  :root {{ color-scheme: dark; --size: 24px; }}
  body {{ margin: 0; background: #232323; color: #ddd; font: 14px/1.4 system-ui, sans-serif;
          --border: #484848; --surface: #2b2b2b; --header: #191919; --muted: #aaa;
          --icon: #fff; --link: #8fbee8; }}
  body.light {{ color-scheme: light; background: #f0f0f0; color: #222; --border: #ccc;
                --surface: #ddd; --header: #fafafa; --muted: #555; --icon: #2b2b2b; --link: #174e80; }}
  header {{ background: var(--header); padding: 14px 18px; border-bottom: 1px solid var(--border); }}
  h1 {{ font-size: 19px; margin: 0 0 4px; }}
  .meta, small, .absent {{ color: var(--muted); font-size: 12px; }}
  .controls {{ display: flex; gap: 12px; align-items: center; margin-top: 9px; flex-wrap: wrap; }}
  input, select {{ font: inherit; }}
  table {{ border-collapse: collapse; width: 100%; }}
  td, th {{ text-align: left; vertical-align: middle; border-bottom: 1px solid var(--border); padding: 8px; }}
  th {{ position: sticky; top: 0; background: var(--header); }}
  tr:hover td {{ background: var(--surface); }}
  .svg {{ min-width: 62px; }}
  .glyph {{ display: block; width: var(--size); height: var(--size); background: var(--icon);
            opacity: .8; mask: var(--art) center / contain no-repeat; }}
  .glyph.fixed-paint {{ mask: none; background: var(--art) center / contain no-repeat; }}
  .light .glyph.fixed-paint {{ background-image: var(--art-light); }}
  .light-master, .light .glyph:has(+ .light-master) {{ display: none; }}
  .light .light-master {{ display: block; width: var(--size); height: var(--size); object-fit: contain; }}
  .ps {{ display: block; width: auto; height: auto; }}
  .catalog-glyph {{ display: block; width: var(--size); height: var(--size); object-fit: contain; }}
  body:not(.light) .catalog-glyph.mono {{ filter: invert(1); }}
  small {{ display: block; max-width: 220px; overflow-wrap: anywhere; }}
  a {{ color: var(--link); }}
</style>
</head>
<body>
<header>
  <h1>{html.escape(title)}</h1>
  <div class="meta">{meta} &nbsp; {licenses}</div>
  <div class="controls">{controls}</div>
</header>
<table><thead><tr>{headings}</tr></thead><tbody>{''.join(rows)}</tbody></table>
<script>
  const query = document.querySelector('#q');
  const kind = document.querySelector('#kind');
  const surface = document.querySelector('#lite');
  const size = document.querySelector('#size');
  const rows = document.querySelectorAll('tbody tr');
  function filterRows() {{
    const text = query.value.trim().toLowerCase();
    for (const row of rows) {{
      row.hidden = !row.dataset.search.includes(text)
        || (kind && kind.value !== 'all' && row.dataset.kind !== kind.value);
    }}
  }}
  query.addEventListener('input', filterRows);
  kind?.addEventListener('change', filterRows);
  size.addEventListener('change', () => document.documentElement.style.setProperty('--size', size.value + 'px'));
  surface.addEventListener('change', () => {{
    document.body.classList.toggle('light', surface.checked);
    for (const image of document.querySelectorAll('.ps, .catalog-glyph')) {{
      const source = surface.checked ? image.dataset.light : image.dataset.dark || image.dataset.light;
      image.src = source;
      image.parentElement.href = source;
    }}
  }});
</script>
</body>
</html>
'''


if __name__ == '__main__':
    main()
