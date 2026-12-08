# Proposal: move-drag-across-documents

## Why

Issue #1770: the owner wants to drag one image into another with the Move
tool, as in CS6, and found only copy and paste. A Move-tool drag already copies
the layer when the pointer reaches another document's tab (#231), but:

- With documents tiled side by side or floating in their own windows, dragging
  onto the other document's canvas does nothing: the hand-off only looks for a
  tab, and a canvas drop copies into the active document, not into the one under
  the pointer.
- The copy keeps its source document coordinates. CS6 drops it where the
  pointer is released, and Shift centres it.
- With a selection active, the Move tool drags the selected pixels, and those
  never cross to another document.
- A destination of another color mode or bit depth refuses the drop. CS6
  converts the copy.

## What Changes

- The Move-tool hand-off fires over another document's tab or canvas, in the
  tab strip, a tiled layout, or a floating window. A canvas drop targets the
  canvas's own document and makes it active.
- A Move-tool drop places the copies so the content stays under the pointer as
  it was grabbed. Shift centres them on the destination canvas, or keeps their
  position when both documents have the same pixel size. A tab drop centres
  them. Layers-panel drags keep today's placement.
- A Move-tool drag of selected pixels onto another document copies those pixels
  into a new layer there, placed by the same rules. The source is unchanged.
- A layer or pixel copy into a Grayscale, RGB, CMYK, or Lab document of another
  mode or depth is converted to the destination's mode and depth by the
  `Image > Mode` conversions. A Bitmap, Indexed, Duotone, or Multichannel
  destination of another mode still refuses, and the status bar says why.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/layers-panel`: "Drag a layer into another document" gains the canvas
  hand-off, the canvas target, Move-tool placement, and conversion in place of
  the mode refusal.
- `tools/selection-content-move`: adds dragging selected pixels into another
  document.
- `color/image-mode-conversion`: adds the conversion of copied layers.

## Impact

- `crates/pictura-render`: `layer_ops/transfer.rs` gains conversion, placement,
  and the selection copy (new `transfer_convert.rs`, `transfer_place.rs`).
- `crates/pictura-app`: the clipboard bridge (`copy_layers_from_document` gains
  a placement; new `copy_selection_from_document`), `frame.cpp`,
  `file_drop_router.cpp`, `tool_move.cpp`, `tools_selection_move.cpp`, the drag
  payload helpers, and a new Qt suite `tst_move_drag_documents`.
- No new dependencies.
