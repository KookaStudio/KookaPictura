# Proposal: quick-compare-divider-bounds

## Why

Issue #1733 reports that the Quick Compare divider can be dragged into the empty
canvas margin when the document is zoomed out. The divider is a fraction of the
canvas widget, so its ends map to the widget edges instead of the document's.
The Before clip, the drawn line, the handle and the grab zone all inherit that
out-of-bounds position.

## What Changes

- Clamp the divider's widget position to the document's widget-space rect: the
  crop canvas when a crop box is active, turned by Rotate View.
- Draw the line and handle across the visible document only, and make the grab
  zone match the drawn line.
- Keep the divider as a widget fraction, so it stays put on screen while the
  document covers that position; a divider at an edge follows that edge.
- Add Qt Test coverage for both split axes, the chrome/grab zone, and a rotated
  view.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/quick-compare`: the view-modes requirement now keeps the divider inside
  the document.

## Impact

- `crates/pictura-app/cpp/image_view.h`,
  `crates/pictura-app/cpp/image_view_document.cpp`: expose the document's
  widget-space rect.
- `crates/pictura-app/cpp/image_view_compare.cpp`, `.h`: clamp the divider,
  span the chrome to the document and match the grab zone.
- `crates/pictura-app/cpp/tests/tst_quick_compare.cpp`: regression tests.
- No new dependencies.
