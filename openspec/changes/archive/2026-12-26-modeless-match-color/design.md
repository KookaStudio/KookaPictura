## Context

[Adobe's layer matching guide](https://helpx.adobe.com/photoshop/desktop/adjust-color/selective-color-adjustments/match-color-of-two-layers-in-the-same-image.html) describes choosing the target document as Source and using a layer or Merged. [Qt's modeless dialog guidance](https://doc.qt.io/qt-6/qdialog.html#modeless-dialogs) uses show with a retained dialog.

## Decisions

Keep one parent-owned dialog. Restrict sampling to the target, leaving other application input available. Render the visible transfer into a temporary canvas overlay. Restore the filter operation before control returns to Qt, so save, source statistics and other edits always see the unadjusted document. Sample the overlay in Info and coalesce drag changes.

## Risks

Guard canvas and view pointers and invalidate the dialog on changes to the target. An intervening operation must retain its own sampler and preview. Theme the Info viewport and content explicitly.
