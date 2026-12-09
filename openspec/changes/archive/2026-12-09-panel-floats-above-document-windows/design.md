# Design

## Context

`DocumentFloatWindow` is a frameless `Qt::Window` top-level transient for the
frame (or an in-frame child overlay in tests and on Wayland). `PanelFloat` is a
frameless `Qt::Tool` top-level transient for the frame (or an in-frame child
overlay on Wayland and in tests). Both are direct children of the frame.

`DocumentRegistry::raiseDocumentFloat` raises the document float and then asks
the frame to raise panel overlays through the `raisePanelOverlays` hook, but it
returns early for a top-level document float. The frame's hook also skips
`PanelFloat` windows (`if (!panel->isWindow())`), so only child overlays are
raised. The result is that an active top-level document float stacks above a
top-level Tools panel (#1783).

## Goals / Non-Goals

**Goals:**

- Keep every floating panel overlay (Tools column, torn-off group or column)
  above floating document windows.
- Keep the change platform-adaptive: child overlays keep their existing order,
  and top-level overlays are raised where the window system honors it.
- Cover the wiring with an automated test.

**Non-Goals:**

- Keeping the docked frame chrome (options bar, docked columns, menu) above a
  floating document window. That would require hosting documents inside the
  frame, a larger change.
- Changing dialog stacking.

## Decisions

### D1. Raise the panel overlays after every document float

Remove the `isWindow()` early return in `DocumentRegistry::raiseDocumentFloat`
so the `raisePanelOverlays` hook runs for top-level floats as well as child
overlays. The document float is raised first and the panels after it, so the
panels end up on top.

When the raise comes from `activateDocWindow`, the window activation can raise
the document again after the first panel raise. `DocumentFloatWindow` reports
`WindowActivate` through `onActivated`, which routes back to
`activateDocWindow`; that path calls `raiseDocumentFloat` once more after the
window is active, so the panels finish above it. Clicking an already-active
float does not re-raise, but the panels are already above from the activation.

### D2. The frame hook raises top-level floats too

`PicturaMainWindow`'s `raisePanelOverlays` hook drops the
`if (!panel->isWindow())` guard and raises every direct-child `PanelFloat`.
Raising a hidden overlay is a no-op, and raising a child overlay keeps the
existing in-frame behavior.

### D3. A ZOrderChange probe makes the top-level path testable

Offscreen CTest has no window manager, so native stacking cannot be asserted
there. `PanelFloat` counts `QEvent::ZOrderChange`, which Qt sends when a widget
is raised (including a top-level `Qt::Tool`). The test tears off the Tools
column, floats and then re-activates a document window, and asserts the panel's
raise count grew. The actual visual stacking on X11 is a manual check.

## Risks / Trade-offs

- On Wayland the compositor owns top-level stacking, so raising a `Qt::Tool`
  overlay is best effort. This matches the existing platform-adaptive overlay
  behavior and the spec's Wayland placement rule.
- A modeless dialog that overlaps a floating panel can end up below it. Qt gives
  a `Qt::Tool` overlay the floating level on macOS already, so this keeps the
  platforms consistent rather than introducing a new divergence.
- `raise()` can briefly flicker when a programmatic activation raises the
  document after the panels; the follow-up `WindowActivate` raise settles it.

## Migration Plan

Change the registry and frame wiring, add the probe and the test, then build and
run `tst_document_float`. To roll back, restore the early return and the child
overlay guard and drop the test.
