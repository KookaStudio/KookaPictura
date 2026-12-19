## Why

Gradient and Paint Bucket were not recorded into custom actions, and the rest of
the toolbar's paint, fill, selection, move, crop, and healing tools had the same
gap. Users could record Brush, Pencil, Crop, and a few commands, but could not
replay most toolbar work.

## What Changes

- Record Gradient and Paint Bucket as app-native `tool.gradient` and
  `tool.paintBucket` command steps and replay their options.
- Record and replay the paint, stamp, eraser, retouch, and toning strokes with
  their shared brush settings and tool-specific options, including sampled
  brushes.
- Record and replay Magic Eraser, Move, marquee tools, lasso tools, Magic Wand,
  Quick Selection, Perspective Crop, Spot Healing, Healing Brush, Patch,
  Content-Aware Move, and Red Eye as app-native tool command steps.
- Keep mask strokes and unsupported native strokes refused with a named
  diagnostic.

## Capabilities

### Modified Capabilities

- `document/action-engine`: toolbar tool strokes and tool commands record and
  replay with their captured options.

## Impact

`crates/pictura-script` (tool command classification and recorder validation),
`crates/pictura-app` (tool handlers, Rust stroke replay, command executors, Qt
regression tests), and the action-engine spec. No document format or dependency
change.
