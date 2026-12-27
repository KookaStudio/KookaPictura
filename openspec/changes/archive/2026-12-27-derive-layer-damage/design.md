## Context

The renderer owns influence, including clipping and knockout rules. Type preview already uses ink bounds on the base branch. Compare that implementation with the new path and a full-composite control.

## Decisions

Resolve affected paths in the edit module before presenting or recording an edit. Capture the old reach before mutation when the layer can move or shrink. Preserve ink trimming and unrestricted type history scanning. Preserve structural link invalidation and existing paint-specific rectangles. A missing bound requires a full composite. The existing `tools/bounded-tool-commit` and `tools/magic-eraser-gradient-commit-responsiveness` contracts require a full refresh for styled fills and Magic Eraser edits. Their written rectangles do not bound effects elsewhere in the stack.

Qt's [QRegion union](https://doc.qt.io/qt-6/qregion.html#united) covers both areas and [QWidget update](https://doc.qt.io/qt-6/qwidget.html#update) accepts a region. The existing presenter uses a single bounding rectangle. Keep this conservative representation across the bridge.

## Risks

Shrinking effects can leave old pixels behind. Compare against a fresh CPU render and count full composites. Keep document-wide operations on the full path.

## Docker profile

The 4000×4000 CPU profile measures a type colour edit through `present_core`, excluding Qt delivery and asynchronous tile generation. Each result is the median of ten events after one warm-up event.

| Revision | Regional preview | `Edit::Full` control |
| --- | ---: | ---: |
| Base `54d96f68b` | 4.24 ms | 4.04 ms |
| Named layer edits | 3.34 ms | 2.67 ms |

The fixture's composite is non-authoritative. The full edit invalidates the frame and leaves pixel generation to subsequent tile requests. Both medians measure synchronous work only. The damage tests independently assert byte equality with a fresh CPU render and count when the edit takes the full path.
