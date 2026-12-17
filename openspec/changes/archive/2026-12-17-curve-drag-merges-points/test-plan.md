# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `sw_curve_merge` | With Curves controls on, load `0,0 100,100 130,180 255,255`, press on the point at 130 and drag to input 100. | Three points remain; the selected point is at input 100 with the drag output. | `tst_shared_widgets::curveDragMergesNeighbour` |
| `sw_curve_merge_many` | Load `0,0 80,80 100,100 130,180 255,255`, press on 130 and move to input 60 in one move. | Points at 80 and 100 are removed; four points become three. | `tst_shared_widgets::curveDragMergesCrossedPoints` |
| `sw_curve_merge_plain` | Without Curves controls, load the same four points and drag the point at 130 onto input 100. | Three points remain; the dragged point is at input 100. | `tst_shared_widgets::curveDragMergesWithoutCurvesControls` |
| `sw_curve_merge_guard` | Drag an interior point onto the white endpoint; separately, select a point and call `moveSelected` with a neighbour's input. | Point count is unchanged in both cases; the moved point stops one level short. | `tst_shared_widgets::curveMergeKeepsEndpointsAndNumericClamp` |
