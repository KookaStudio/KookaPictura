# Icon and cursor artwork

The [offline icon catalog](../../sol-icon-catalog.html) shows the named Sol
artwork in `glyphs/` alongside its catalog IDs, descriptions, tags, and current
bindings. The [desktop icon review](../../icon-review.html) shows the rendered
app variants. Project artwork uses the [MIT artwork license](../../LICENSES/Kooka-Pictura-Icons-MIT.txt).
The Discord and GitHub marks use [Simple Icons' CC0-1.0 license](../../NOTICE.md#icon-assets).

The [icon map](../icons/app-map.json) defines the stable `glyphs` catalog and
the app's `bindings`. A binding points both to a catalog glyph and to its
render SVG. Multiple IDs can use the same render file. The
[cursor map](../cursors/map.json) records glyphs, descriptions, tags, and
bindings with hotspot and offset settings. Paths are relative to the artwork
root for icons and to the cursor directory for cursor glyphs.

Builds stage the files in `build/artwork/`. Installed copies live under
`share/kooka-pictura/artwork/`, or `Contents/Resources/artwork/` in a macOS
bundle. Replace an SVG at its mapped path or edit a binding, then restart the
app. For development, `PICTURA_ARTWORK_ROOT` selects a complete artwork root
containing both maps. The app reads the maps at startup and prepares the
variants used by the UI. It caches rendered icons and cursors under Qt's
per-user application cache directory in `visual-artwork-v1/`. The cache key
uses the SVG bytes and the render settings. Editing one SVG or binding
preserves the cache for other variants.

Run `python3 scripts/sync-icon-assets.py` after changing desktop artwork used
in the website or Qt stylesheets. Run `python3 scripts/icon-comparison.py` to
refresh the tracked review and catalog. For the untracked Photoshop
reference comparison, pass `--local /path/to/png-matches.json` and
`--photoshop-output reference-fixtures/icon-photoshop.html` with the local
mapping for your copy of the PNGs.

## Light edition

Every glyph path and binding asset in the map has a companion at the same
path below `assets/light/`. The master and companion share the map entry's
author, source and license, including the CC0 marks. Run
`python3 scripts/light_icons.py` after editing the masters, followed by
`python3 scripts/icon-comparison.py`. The light edition has its own ink,
opacity curves, signal palette, warning keylines and selection pointers.
The channel discs and lookup grid use purpose-drawn geometry. For studies
with unsupported SVG clipping, the generator reuses the flattened paths
from the corresponding desktop binding, under the same license.
The checked indicator sits on a saturated highlight and keeps its white tick.
The provenance guard compares the complete generated tree and installed files.
