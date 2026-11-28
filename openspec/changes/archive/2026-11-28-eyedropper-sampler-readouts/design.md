# Design

## Context

`ToolController` owns temporary sampling and paint outlines, while `ImageView` clears its outline on pointer leave and emits focus-loss and modifier signals. Non-left releases also reach the release handler. The Info panel currently uses a single label populated on full refresh; its colour blocks already format colour models, convert CMYK through the working profile, and use a scene-pixel path for native HDR. Sampler markers are ordered document annotations.

## Goals / Non-Goals

**Goals:** Keep the outline and pointer routing consistent at each ownership transition; present each annotation's own stable colour data with independent controls and responsive layout.

**Non-Goals:** New PSD serialization, saved readout preferences, proofing transforms, per-pixel layer opacity, or new colour conversions. Keep cursor readouts and their performance contract intact.

## Decisions

- Derive outline visibility from the same eligible-tool and active-gesture ownership as temporary sampling, not from Alt alone. Update at modifier, press, release, focus loss, pointer exit, canvas unbind and tool transitions; clear rather than restore when the pointer is outside. Preserve an already-started paint gesture and reserved Alt gestures. Ignore non-left releases while the left sampling gesture remains held. Cancel sampling ownership on focus loss, including when release may be lost; pointer leave clears the outline but does not cancel a captured left-button drag, which continues on re-entry until release or cancellation.
- Replace the sampler label with a dedicated compact grid reusing Info readout styling, menus and conversions. Two equal columns are used when both cells fit; otherwise reflow to one column, preserving visual and keyboard order. Use sampled document positions, not the cursor, when refreshing each cell; document/annotation changes refresh cells, including live marker moves before release and the final position, and cursor motion alone does not recompose them.
- Use RGB 8-bit defaults for the four visual slots. Modes and depths are panel-session settings associated with the numbered slots, kept across refresh and document switches; deletion reindexes markers and each resulting number uses that slot's settings. Do not persist them on disk or attach them to marker data.
- Offer a per-cell menu with Actual Color, RGB, Grayscale, HSB, CMYK, Lab and Total Ink using existing conversions. Do not offer Proof Color (currently an alias) or Opacity (active-layer rather than sample-specific). Reuse the existing depth formatting: 16-bit fallback scales the 8-bit composite; 32-bit Actual/RGB/Grayscale uses native scene values when available and otherwise the existing scaled fallback. Do not imply native 16-bit precision.

## Risks / Trade-offs

- [Cursor override and brush outline can disagree] → Drive both from the router's ownership conditions, including competing canvas samplers, pan and active strokes; exercise lifecycle transitions.
- [Sampling point values can accidentally follow pointer] → Cache each marker's own position and refresh after document or annotation changes; test off-canvas pointer and multiple documents.
- [Depth conversion can imply unsupported precision] → Retain existing explicit scaled fallback and test native scene values separately.
