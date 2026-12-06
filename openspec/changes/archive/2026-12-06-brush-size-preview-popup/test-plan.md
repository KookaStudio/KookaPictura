# Test plan

Covers every scenario in this change's delta. All rows are automated; there are
no manual rows.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Opening shows the ring at the last canvas pointer position | Hover the Brush at an image position, then open the picker | Outline is active at that image position with the brush size as its diameter | `tst_brush_outline::pickerPreviewShowsAtLastHover` |
| Opening without a known pointer uses the canvas centre | Open the picker before any canvas hover | Outline is active at the canvas-centre image position | `tst_brush_outline::pickerPreviewFallsBackToCentre` |
| Size changes update the ring live | With the picker open and the pointer off the canvas, change the picker's Size control | The outline diameter follows the new size without a canvas move | `tst_brush_outline::pickerPreviewTracksSizeWhileOpen` |
| Hardness changes keep the ring live | With the picker open, change the Hardness control | The outline stays active at the retained position with the current size | `tst_brush_outline::pickerPreviewTracksSizeWhileOpen` |
| Moving onto the picker keeps the ring | With the picker open and the ring showing, send the canvas a Leave event | The outline is still active at the retained position | `tst_brush_outline::pickerPreviewSurvivesPointerLeavingCanvas` |
| Closing clears the ring | Hide the open picker | The canvas outline is cleared | `tst_brush_outline::pickerPreviewClearsOnClose` |
