# Design

## Context

The canvas and its specialized handlers already select logical cursor IDs. `crates/pictura-app/cpp/icons.cpp` uses each ID as a Qt resource filename, renders the corresponding SVG into a 24-logical-pixel cursor at the application DPR, and caches the result by ID, hotspot, rotation, and DPR. Callers supply hotspots from the tool catalogue or their own action point for specialized cursors. The developer cursor guide lists older values for some tools, including the lasso family.

## Goals / Non-Goals

**Goals**

- Keep cursor artwork reusable independently of the tool and state that select it.
- Align each glyph to its existing runtime hotspot and retain the current fallback and cache behavior.
- Keep this migration within cursor assets, bindings, rendering, and their documentation and coverage. Tool behavior, UI icon glyphs, and attribution cleanup have their own scope.

## Decisions

### Bundle the library once

Store the complete numbered Sol source set under `assets/cursors/glyphs/` and register each glyph once under `:/cursors/glyphs/` in `assets/pictura.qrc`. Include the unassigned glyphs so future tools can reuse them. Record the Sol source and the project MIT artwork license in the cursor provenance. For an existing cursor state with no usable match, draw a project-owned supplemental SVG in the same library and document its derivation. Retire the individual per-ID SVG files and their resource entries after all previous IDs have a valid binding.

### Resolve logical cursor IDs through JSON

Bundle `assets/cursors/map.json` with the cursor resources. The `bindings`
object maps each logical ID to a glyph filename and an optional `offset` pair.
Binding descriptions and tags describe how the app uses the artwork. The
`glyphs` object catalogs every available filename with its own description and
search tags, including the unassigned numbered Sol glyphs.

Qt reads the bindings once and resolves filenames inside the bundled glyph
directory. Multiple IDs can use the same SVG with their own placement.

```json
{
  "bindings": {
    "tool.eyedropper": {
      "glyph": "f1017.svg",
      "description": "Eyedropper for sampling a color from the canvas.",
      "tags": ["sampling", "eyedropper", "color"]
    }
  },
  "glyphs": {
    "f1017.svg": {
      "description": "Angled eyedropper with a narrow white glass chamber.",
      "tags": ["eyedropper", "sampling", "glass"]
    }
  }
}
```

### Translate the art in logical pixels

The offset defaults to `[0, 0]`. The two finite values are measured on the 32×32 SVG canvas. Positive X moves the glyph right and positive Y moves it down. Apply the offset before rotating the resulting artwork around the existing action hotspot. At rasterization, scale the translation with DPR and retain the existing rounding rule for the caller's hotspot. The pixmap's DPR and the returned Qt hotspot follow the existing renderer's contract.

Keep the current cache keyed by logical cursor ID, hotspot, rotation, and DPR. The bundled mapping is immutable during a run, so a resolved offset is already covered by its logical ID. One render per requested DPR and cache key uses the existing Qt path and gives the migration a direct way to compare 1× and 2× rasterization.

### Carry forward the runtime contract

Inventory the 89 currently registered SVG cursor IDs, including tool, modifier, and special-purpose states. Use the catalogue and actual caller-supplied hotspots as the authority for artwork alignment. The pointer-style lasso and patch use the upper-left hotspot. The Slice and Slice Select bindings align to their blade tips, Sponge aligns to the pointer tip, and Gradient and Color Sampler align to their target centers. Preserve the existing controller and tool-handler selection logic, including their native Qt fallbacks, and update the cursor guide to describe the actual behavior and Sol style.

### Map app-selected standard shapes

Route explicit Qt cursor choices through the same cached loader. Resize and
splitter directions use the corresponding Sol double arrows. Hand, wait, and
busy states use dedicated bindings, with Qt's original shape available as a
fallback. Hidden cursors and native widget inheritance retain their behavior.

### Normalize the visible artwork

Use a 32×32 logical canvas for bundled artwork and mapped cursor pixmaps.
Keep the top-left origin and action hotspot coordinates. Expand artwork
around its action point where there is room for the visible outline.
Scale the compound tailless arrows by 4/3 around their tips, keeping their
companion symbols at the authored size. Scale the standalone workspace glyph
F1004 uniformly around its tip to match the visible height of the black
Path Selection pointer. A logical artwork unit corresponds to a logical
cursor pixel, and the renderer scales the canvas and artwork together for
the requested DPR. The offline comparison shows
the previous 24×24 canvas and current 32×32 canvas at a common pixel scale.

Use consistent arrow, nib, and crosshair sizes within their respective
families. Align each binding to its visual action point and leave enough
room around rotating artwork for its full outline.

## Risks / Trade-offs

- A study glyph's visual tip can differ from the current click point. Use a per-binding offset or a purpose-drawn supplemental glyph if translation would clip important artwork.
- A glyph can be legible on a dark canvas and lose definition on a light one. Review both surfaces at 1× and 2× using the Qt renderer so the preview shows the bundled rendering behavior.
- A cursor state can resolve to the wrong artwork even when its resource exists. Compare each logical ID with its previous appearance and cover representative modifier and hover routes in Qt tests.

## Migration Plan

1. Capture the old cursor ID inventory and artwork for the local comparison.
2. Stage the complete glyph library, mapping, provenance, and Qt resources. Bind and align each previous ID using its actual runtime hotspot.
3. Switch resource resolution to the bundled map and retire the legacy per-ID assets. Keep the compatibility checks tied to the captured ID inventory.
4. Generate the offline comparison with `scripts/cursor-comparison.py` from the current assets and the pinned pre-migration Git revision, then review the artwork and hotspots. Reverting the renderer and bundled resource changes together restores the previous cursor set.
