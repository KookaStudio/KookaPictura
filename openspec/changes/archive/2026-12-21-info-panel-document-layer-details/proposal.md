## Why

The Info panel currently shows the cursor colour readouts, selection geometry,
the `Doc:` memory/disk line, color samplers, and tool hints. It gives no
document-level facts such as dimensions in physical units, mode and bit depth,
channel and layer counts, file path, file size on disk, or whether the document
has unsaved edits, and no information about the active layer's type, channels,
or sampled pixel. Issue #1945 asks for these readouts in the Info panel.

## What Changes

- Add always-visible document detail lines below the `Doc:` line: dimensions in
  pixels, inches, and centimetres; colour mode and bits per channel; document
  channels; layer count; on-disk file size; unsaved-edit state; and file path.
- Add always-visible active-layer detail lines: layer name and type, pixel
  dimensions, channel list, and the layer's RGBA sample under the cursor.
- Add bridge helpers for an active layer's channel labels and pixel sample.
- Keep pointer movement free of file stat calls and document/layer metadata
  recomputation; only the cursor-dependent layer pixel readout updates on move.

## Capabilities

### Modified Capabilities

- `ui/info-histogram-panel`: Info panel document and active-layer detail rows.
