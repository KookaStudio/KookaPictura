# Design

## Context

View already owns Proof Setup and Proof Colors. The canvas presents premultiplied display tiles, and the print preview already uses the color engine's Little CMS gamut classifier. Native image resources are retained by PSD and PSB and captured by metadata history edits.

## Goals / Non-Goals

- Give the canvas a gamut warning using the active proof device and the existing display pipeline.
- Keep the assigned pixel ratio with the document and the correction toggle with each view.
- Keep the scope on View and its supporting settings and metadata. New Document presets and format-dependent scaling during import are outside this change.

## Decisions

- Cache the sRGB gamut transform beside the existing soft-proof transform. Classify the straight display samples before applying Proof Colors, then blend the warning colour over marked pixels and restore premultiplication. Use the existing proof exclusions for mask views, Color Range, and read-only compatibility previews. Propagate changes through canvas presentation invalidation and keep warning colour and opacity in typed preferences.
- Store the ratio as the width-to-height value in image resource 1064. Read both published resource versions and write version 2. Keep unrelated resources and opaque trailing bytes, and commit changes as metadata history.
- Apply the ratio along the document x-axis before view rotation. Use the same axis scale for painting, visible bounds, pan limits, and inverse pointer mapping. Fit uses the rotated, corrected bounds. Raw dimensions and file output stay in document coordinates.
- Keep documented video presets as numeric constants and store the editable list in session state. Add or remove presets through Pictura's own dialogs and retain the assigned numeric value when a preset is removed. Reset offers restore defaults and keep custom presets, or restore defaults alone.

## Risks / Trade-offs

- Warning tests use an in-gamut and out-of-gamut pair defined by Little CMS. The existing display pipeline represents the source in display sRGB, so source colours collapsed by that conversion can share one classification. Quick Mask and solo masks bypass the warning.
- Separate view geometry from document metadata so undo, redo, save, and opening another view do not change unrelated view settings. The geometry tests cover rotation, coordinate inversion, width, picking and document overlays.
