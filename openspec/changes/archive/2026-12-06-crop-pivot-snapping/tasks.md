# Tasks

## 1. Geometry

- [x] 1.1 `crop_grip.h`: add the nine pivot anchors, a nearest-anchor snap with a screen-pixel threshold, and `fitRatioAbout`; `tst_crop_grip` covers the anchors, the snap, the no-snap case, and the pivot-anchored ratio fit.
- [x] 1.2 Add the pivot grab radius and marker glyph constants beside the crop handle constants.

## 2. Tool

- [x] 2.1 `CropOptions` keeps the pivot as the rotation point; remove the angle-change re-seat in `tools.cpp`.
- [x] 2.2 `tool_crop.cpp`: place the pivot at the box centre on reset, new box, and reset-box; keep it fixed on move/resize.
- [x] 2.3 Active-state pivot press/drag with nine-anchor snapping; record the pivot in the crop session.
- [x] 2.4 Rotate about the pivot (`rotationCentre`) and scale the active box about the pivot on an options-bar ratio change.
- [x] 2.5 Add the pivot cursor kind and resolve it before handles/body in the active state.

## 3. Overlay

- [x] 3.1 `ImageView::setCropPivot` plus the pivot visibility flag; clear it with the box.
- [x] 3.2 Paint the pivot marker (white target over a dark shadow) inside `paintCropGroupOverlays`; `tst_crop_pivot::pivotMarkerShown` asserts it.

## 4. Tests

- [x] 4.1 Add `tst_crop_pivot` to the `selection` driver in `cpp/tests/CMakeLists.txt`.
- [x] 4.2 `tst_crop_pivot` covers the default pivot, drag, snap/no-snap, marker, cursor, fixed-on-move, rotation, ratio, commit, and undo/redo.
- [x] 4.3 Update the existing drags that start on the new pivot target (`movingTheBoxKeepsThePivot`, the Modern pan drag, and the Classic box move).
- [x] 4.4 `test-plan.md` maps every scenario to an automated test.

## 5. Docs and trackers

- [x] 5.1 Update `docs/03-tools/crop-tool.md` with the draggable pivot and its snapping.
- [x] 5.2 Add the shipped pivot line to `ROADMAP.md`.
