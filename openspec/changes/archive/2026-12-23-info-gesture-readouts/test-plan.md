# Test Plan

The gesture rows drive the real tools through the canvas signals of a
200 × 160, 72 ppi document in a full main window and read the Info panel's
blocks during the drag (`tst_info_gesture`).

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `igr_marquee` | Rectangular Marquee: press (10, 20), move to (70, 50), read, release. | W/H 60 × 30; X/Y 70, 50; top-right still a colour readout. | `tst_info_gesture::marqueeDragShowsItsSize` |
| `igr_zoom_marquee` | Zoom tool: press (10, 20), move to (90, 60), read, release. | W/H 80 × 40. | `tst_info_gesture::zoomMarqueeShowsItsSize` |
| `igr_crop` | Crop tool (box over the whole canvas): press its right edge at (200, 80), move to (120, 80), read, release. | W/H 120 × 160; top-right A `0.0°`; the colour readout returns on release. | `tst_info_gesture::cropDragShowsSizeAndAngle` |
| `igr_crop_rotate` | Crop a box, then drag from outside a corner to rotate it; read. | Top-right A matches the canvas angle readout. | `tst_info_gesture::cropRotationShowsTheAngle` |
| `igr_line` | Line tool: press (10, 10), move to (40, 50), read. | X/Y 10, 10; ΔX/ΔY 30 × 40; A `-53.1°`, D `50.0`. | `tst_info_gesture::lineDragShowsStartDeltaAngleAndDistance` |
| `igr_gradient` | Gradient tool: press (10, 10), move to (40, 50), read. | Same as the line row. | `tst_info_gesture::gradientDragShowsTheAxis` |
| `igr_pen` | Pen tool: press (10, 10), move to (40, 10), read. | X/Y 10, 10; ΔX/ΔY 30 × 0; A `0.0°`, D `30.0`. | `tst_info_gesture::penHandleDragShowsTheHandle` |
| `igr_move` | Fill a box on a new layer, Move tool: press (150, 140), move to (170, 150) then (186, 158), read. | X/Y 150, 140; ΔX/ΔY 36 × 18; A `-26.6°`, D `40.2`. | `tst_info_gesture::moveDragShowsTheOffset` |
| `igr_selection_move` | Select (10, 10, 50, 50); marquee press (30, 30), move to (60, 30), read. | X/Y 30, 30; ΔX/ΔY 30 × 0; A `0.0°`, D `30.0`. | `tst_info_gesture::selectionMoveShowsTheOffset` |
| `igr_units` | Panel in Inches; Line press (0, 0), move to (72, 0). | X/Y 0.00, 0.00; ΔX 1.00; D 1.00. | `tst_info_gesture::lineReadoutFollowsTheUnit` |
| `igr_locale` | Finnish numeric locale; Line press (10, 10), move to (40, 50). | D reads `50,0`. | `tst_info_gesture::lineReadoutUsesTheNumericLocale` |
| `igr_transform` | Free Transform a layer; drag the right-middle handle to double the width. | W/H `200.0%` × `100.0%`; A, H, V `0.0°`; equals the options-bar W/H. | `tst_info_gesture::transformDragShowsScaleAngleAndSkew` |
| `igr_transform_skew` | Free Transform; set a 10° horizontal skew; drag a handle. | Top-right H `10.0°`. | `tst_info_gesture::transformSkewShowsInTheReadout` |
| `igr_idle` | Top-right Lab; select 40 × 30; Line drag and release; hover. | Top-right Lab; W/H 40 × 30; X/Y follows the pointer. | `tst_info_gesture::releaseRestoresTheIdleReadouts`, `tst_info_gesture::moveHandOffClearsTheReadouts` |
| `igr_tool_change` | Start a Line drag, switch to the Brush tool. | Top-right is a colour readout; bottom-right is W/H. | `tst_info_gesture::toolChangeClearsTheReadouts` |
| `info_ruler_measurement` | Ruler mode; set a ruler (2, 3) → (2, 13). | A `-90.0°`, L `10.0`; W/H 0 × 10. | `tst_info_panel::rulerModeSwapsTopRightBlock` |
| `info_ruler_empty` | Ruler mode with no line. | A/L and W/H blank. | `tst_info_panel::rulerModeSwapsTopRightBlock` |
| `info_ruler_off` | Leave Ruler mode with a 4 × 4 selection. | CMYK block; W/H 4 × 4. | `tst_info_panel::rulerModeSwapsTopRightBlock` |
| `info_ruler_keeps_mode` | Top-right Lab at 16-bit; Ruler mode on, then off. | Top-right reads Lab at 16-bit. | `tst_info_panel::rulerModeKeepsTheColorMode` |
| `loc_info_ruler` | Finnish locale; ruler (2, 3) → (2, 13). | A `-90,0°`, L `10,0`. | `tst_info_panel::rulerAngleAndLengthUseNumericLocale` |
