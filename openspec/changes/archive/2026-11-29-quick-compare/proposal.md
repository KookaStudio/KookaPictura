# Proposal

## Why

Photoshop 28.0 (November 2026) added Quick Compare, a before/after view of the
edits made to an image since it was opened. The parity table records it as an
in-scope CC capability with no local equivalent (P-FLT-38, #1515), and the
roadmap lists it as open. Comparing against the opened state today means
stepping through History, which moves the document and can be lost to Clear
History.

## What Changes

- A checkable **View > Quick Compare** command (`view.quickCompare`). It has no
  default shortcut, and the keyboard shortcuts editor can assign one.
- A **Quick Compare** button in the toolbox footer, directly under Quick Mask
  and above Screen Mode, shares the command's checked state.
- The "before" image is the document as it was when its window received it:
  opened, created, duplicated, or made by New Document from a history state.
  Saving does not move it. Reopening the file does. History edits and Clear
  History do not affect it.
- Three view modes: **Left/Right Split View** (the default), **Top/Bottom
  Split View**, and **Single View**. A split shows before on the left (or top)
  and the live canvas on the right (or bottom), divided by a draggable white
  line with a round handle. Single View shows the before image, and a click
  on the canvas, or **Show After / Show Before** in the compare bar's "…" menu,
  flips it. A small Before/After label shows which one is on screen.
- While comparing, the options bar shows a compare page: the mode menu, Zoom
  and Hand buttons that set what a canvas drag does, and a ✓ that ends the
  comparison. A floating compare bar near the bottom of the canvas carries a
  grip that moves it, a "Compare" label, the same mode menu, the "…" menu, and
  **Done**.
- The comparison is view-only. Canvas input never reaches the tools, and the
  document, its selection and its history are untouched. Clicking the button
  or command again, **Done**, ✓, Enter or Escape ends it, and so does picking
  any tool.
- After a crop or a canvas or image size change, the before image is drawn at
  its own pixel size, anchored at the canvas origin and clipped to the current
  canvas. Before-side areas it doesn't cover show the transparency
  checkerboard.
- Comparison state belongs to each canvas window, so two windows can compare
  independently. The command and button follow the active window.

## Capabilities

### New Capabilities

- `ui/quick-compare`: the Quick Compare entry points, the before baseline, the
  view modes and divider, the compare bars, the navigation allowed while
  comparing, and the exit rules.

### Modified Capabilities

None.

## Impact

- **Rust app:** a module, `tiles/quick_compare.rs`, declared through the
  existing `color_management` bridge. It holds the baseline document clone,
  which shares tiles copy-on-write, and a tile pyramid built with the existing
  display tile builder.
- **C++ shell:** the canvas, toolbox footer, options-bar page stack, frame
  wiring, a new floating bar widget, and a new `tst_quick_compare` Qt suite.
- **Command catalogue:** one command, plus one row in each golden TSV.
- **Assets:** one custom outline-style icon (`view.quickCompare`), listed in the
  icon map. No new dependencies, and no change to document formats or History.
