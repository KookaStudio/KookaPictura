# Design

## Context

The host changes two adjacent sizes with setSizes and expects a splitterMoved handler to repair the inner one. A programmatic size assignment has no such guaranteed notification. The last native handle escapes the loop that disables mouse input. [Qt splitter documentation](https://doc.qt.io/qt-6/qsplitter.html#handleWidth-prop) explains why even a zero-width handle overlaps panes.

## Goals / Non-Goals

One grip owns each edge, including in mirrored layouts. Retain the existing shared normal minimum, scaled UI limits, fixed Tools and vertical group sizing. The 280 example exercises the arithmetic independently of the real normal minimum of at least 300 at default scale.

## Decisions

- Disable mouse input on every native central handle. Take the physical side from the owner and use [global mouse coordinates](https://doc.qt.io/qt-6/qmouseevent.html#details) so moving the grip cannot feed back into the delta.
- Compute bounded growth against the press-time canvas slack. Apply the full size list in one pass so intermediate panes retain their geometry. The document remains the only stretching pane.
- Keep requested widths separate from transient geometry. Save an optional stripWidth for iconic columns alongside the existing normal width. An explicit collapse still starts narrow. Reuse rail button tracking when the rail moves.

## Risks / Trade-offs

A constrained splitter can report a smaller live width than requested. Use live widths for drag bounds and preferred widths for workspace snapshots. Exercise both through window-level Qt events so native handle interception cannot pass unnoticed.
