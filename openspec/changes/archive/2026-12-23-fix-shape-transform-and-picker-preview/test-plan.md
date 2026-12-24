| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| slt_overlay_preview | On a curved shape layer, use Ctrl+T, drag a corner, and release. Cancel and repeat, apply, and undo. | Curve, anchors and direction handles follow the preview while geometry and history stay committed. Cancel restores the original overlay, apply records one state, and undo restores the original geometry. | `tst_shape_transform::scalePreviewMovesShapePathOverlay` |
| csl_picker_window_resize | Drag the picker grip out, close and reopen the popup, then shrink it. | The popup and layout resize together, the resized popup remains within the screen and retains its size when reopened, and the grip stays inside the window. | `tst_custom_shape_libraries::pickerViewsAndGroups` |
