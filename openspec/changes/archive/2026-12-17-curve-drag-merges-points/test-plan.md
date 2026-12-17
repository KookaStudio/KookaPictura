# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `sw_curve_merge` | With Curves controls on, load `0,0 100,100 130,180 255,255`, press on the point at 130 and drop it at (102, 97), over the point at (100, 100). | Three points remain; the selected point is at (102, 97). | `tst_shared_widgets::curveDragMergesNeighbour` |
| `sw_curve_merge_many` | Load `0,0 40,170 128,140 180,220 255,255`, drag the point at 128 to (200, 60), below and past 180, then back to (150, 77). | All five points remain; the dragged point is at (150, 77). | `tst_shared_widgets::curveDragPastPointKeepsIt` |
| `sw_curve_merge_reach` | Load `0,0 100,100 150,150 200,200 255,255`, drag the point at 100 so the cursor is over (200, 200). | All points remain; the dragged point is at (149, 200). | `tst_shared_widgets::curveDragKeepsShieldedPoint` |
| `sw_curve_merge_stack` | Load `0,0 100,100 101,102 160,180 255,255`, drag the point at 160 to (101, 101) in one move. | Both 100 and 101 are removed; three points remain with the dragged one selected at (101, 101). | `tst_shared_widgets::curveDragMergesStackedNeighbours` |
| `sw_curve_merge_plain` | Without Curves controls, load `0,0 100,100 130,180 255,255` and drag the point at 130 over (100, 100). | Three points remain; the dragged point is at input 100. | `tst_shared_widgets::curveDragMergesWithoutCurvesControls` |
| `sw_curve_merge_guard` | Drag an interior point over the white endpoint; separately, select a point and call `moveSelected` with a neighbour's input. | Point count is unchanged in both cases; the moved point stops one level short. | `tst_shared_widgets::curveMergeKeepsEndpointsAndNumericClamp` |
