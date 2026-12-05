# Sol icon catalog

The [Sol catalog](../../sol-icon-catalog.html) shows the named non-cursor
SVGs from the icon study. OpenAI Codex authored the vector artwork under the
[project MIT license](../../LICENSES/Kooka-Pictura-Icons-MIT.txt). The artwork
in `glyphs/` uses lowercase filename stems as stable glyph IDs.

The [app map](../icons/app-map.json) records the app ID, provenance, and optional
`glyph` and `asset` bindings. The glyph points to the catalog source. An asset
binding points to an existing app ID that owns the same normalized render
SVG. For example, `layers.newLayer` and `actions.newAction` use the catalog
glyph `plus` and share the render SVG for `actions.newAction`.

The app-facing SVGs in `assets/icons/` follow the theme tinting contract.
Catalog artwork can carry its authored shades and details. Controls that
need different render geometry keep separate app-facing files. Qt bundles
the app renders at their existing URLs. Catalog SVGs and cursor artwork
have separate inventories.

Run `python3 scripts/sync-bootstrap-icons.py` to regenerate resource aliases,
website copies, and provenance. Run `python3 scripts/icon-comparison.py` to
refresh the app comparison and offline catalog.
