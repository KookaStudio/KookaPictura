## Context

The View and Zoom menus both call ImageView::printSize with the active document PPI. The pan reveal margin in canvas_range.h is a separate widget spacing policy and stays unchanged.

## Decisions

Read QWidget::screen() at dispatch. Qt reports physicalDotsPerInch() in the device-independent coordinates used by QWidget geometry. Divide that density by document PPI once. For example, 120 widget units per inch on a 2× screen with a 300 ppi document gives 40% zoom and 240 device pixels per inch.

Use logical DPI as a best estimate only when the physical reading is nonpositive or nonfinite. With no screen, no usable density or invalid PPI, preserve the current view. Continue through setZoom for normal limits and anchoring.

## Limitations

Physical accuracy depends on platform display metadata. This change does not add calibration or continuously rescale when a window moves.

## References

- [Qt QScreen physical DPI](https://doc.qt.io/qt-6/qscreen.html#physicalDotsPerInch-prop)
- [Qt High DPI coordinate model](https://doc.qt.io/qt-6/highdpi.html)
