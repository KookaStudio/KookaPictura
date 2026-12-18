# Design

## Context

`pictura_paint::stroke::SampledTip` already stamps native sampled brush presets. `PresetStore` publishes library changes and exports the same brush payload through the native `.kpset` format. Brush and Pencil use the CPU stroke raster, which already accepts a procedural bristle dab. Their options share the `PaintOptions` and `PaintTip` representations.

## Goals

- Route authored tips through the same preset store, catalogue entry, and stroke operation as imported tips.
- Reuse the Brush panel and picker, keeping natural media controls on the Brush Tip Shape page.
- Keep generated coverage deterministic for fixed stroke input and isolate it from other tip families.

## Decisions

- Bound an authoring capture to a 2,500 × 2,500 selection rectangle. Use the working composite rendered over the selection with the active layer's raster mask disabled in a temporary document snapshot. Compute coverage from inverted sRGB grayscale, image alpha, and selection coverage. Preserve feathered edges and source aspect ratio. Use edit/selection revisions across the modal naming dialog and publish a normal native brush row through `PresetStore`.
- Store the original sample diameter and preview with the selected sampled preset in `PaintOptions`. Use the saved bitmap for stamping. Disable its editable hardness fields and let Use Sample Size restore its original longer dimension.
- Add copyable procedural media parameters to the CPU stroke config and generate an erodible or spray dab when a matching tip is chosen. Keep sampled, bristle, and media tips mutually exclusive. Erodible wear advances on placed dabs based on softness and pressure. Track wear across successful strokes in the active tool settings, show it in the existing tip preview, and reset it with Sharpen Tip.
- Rasterize spray into a bounded reusable-resolution coverage tile per placed dab. Use the existing per-dab seed and pressure to vary droplet placement and footprint. Normalize distortion, granularity, spatter size, and spatter amount each to 0–100. The user's ordinary size, flow, opacity, spacing, and Airbrush build-up choice still enter through the existing controls.
- Store reusable procedural settings with the existing Brush/Pencil options. Match sampled-tip action recording by refusing shapes whose full replay encoding has no existing representation. Normal document history retains the committed pixels for undo and redo.

## Risks and trade-offs

- The sampled interpolation and procedural media algorithms are independent approximations. The spray uses a bounded tile so very large tip diameters do not allocate a large spray image at every dab.
- Very large authoring captures are admitted through the app's memory budget. A cancelled or refused capture does not publish to the library.
