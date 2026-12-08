# Test Plan — alt-scale-about-pivot

One row per scenario in the modified `document/transform-reference-point`
requirement. The rows above the Alt rows are the requirement's existing
scenarios, which keep their existing coverage.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Rotating about a moved pivot keeps it fixed | Move the pivot and the layer, set the angle | The pixel at the pivot is unchanged | `pictura-app::rotation_keeps_the_pivot_image_point_fixed`, `tst_transform_options::pivotStaysDuringRotation` |
| Relative X/Y is an offset from the origin | Turn relative positioning on and set X to 10 | Pivot x is the origin x plus 10 | `tst_transform_options::relativePositioningOffsetsFromTheOrigin` |
| Link applies one factor to both axes | Set W to 150 with the link on | Both scales are 1.5 | `tst_transform_options::widthLinkScalesBothAxes` |
| H skew shears the layer | Set H to 30° and commit | Vertical edges deviate 30°; one state | `tst_transform_options::angleAndSkewSettersReachTheSession`, `pictura-app::h_shear_moves_the_left_edge` |
| `distort_pivot_carry` | Drag a Distort corner | The pivot moves with the box and keeps its place | `pictura-app::distort_carries_the_reference_point`, `tst_transform_distort::pivotFollowsTheCorner` |
| `perspective_pivot_carry` | Spread one edge with the pivot at the centre | Pivot stays at the corner average | `pictura-app::perspective_carries_the_pivot_bilinearly`, `tst_transform_perspective::pivotStaysAtTheCornerAverage` |
| `pivot_follows_move_and_scale` | Move the box, then scale it with a handle away from the pivot | The pivot keeps its source-frame place and follows the box | `tst_transform_options::pivotFollowsMoveAndScale` |
| `pivot_follows_base_scale` | Give a Free session a projective base, then scale with a handle | The pivot follows the box's projective map | `pictura-app::scale_base_carries_the_pivot` |
| `pivot_stays_during_rotation` | Rotate by dragging the rotate band | The pivot's document position is unchanged | `tst_transform_options::pivotStaysDuringRotation` |
| `alt_scale_corner` | Move the pivot off-centre; drag a corner with Alt | Pivot fixed; every corner scales away from it by one per-axis factor; the opposite corner moves | `pictura-app::alt_corner_scale_keeps_the_pivot_fixed`, `tst_transform_alt_scale::altCornerScalesAboutThePivot` |
| `alt_scale_edge` | Drag the right side handle with Alt, pointer also moving vertically | Left side moves left; pivot fixed; height unchanged | `pictura-app::alt_edge_scale_leaves_the_other_axis`, `tst_transform_alt_scale::altEdgeScalesOneAxis` |
| `alt_scale_shift` | Drag a corner with Alt+Shift | Equal scales; pivot fixed | `pictura-app::alt_shift_corner_scales_uniformly_about_the_pivot` |
| `alt_scale_toggle` | Drag a corner; press, release, press Alt with the pointer still | Pivot scale, anchored scale, pivot scale; session open; history unchanged | `pictura-app::alt_scale_recomputes_from_the_press`, `tst_transform_alt_scale::altToggleSwitchesWithoutCommitting` |
| `alt_scale_mode` | Edit > Transform > Scale; drag a corner, then hold Alt | Pivot fixed | `tst_transform_alt_scale::scaleModeAltScalesAboutThePivot` |
| `alt_scale_base` | Free session with a projective base; drag a side handle with Alt | Pivot fixed; the opposite side moves | `pictura-app::alt_scale_base_keeps_the_pivot_fixed` |
| `alt_scale_ctrl` | Drag a corner with Ctrl+Alt | Only that corner moves | `tst_transform_alt_scale::ctrlAltCornerStillDistorts` |

## Manual checks

- In the running app, drag a Free Transform corner and tap Alt several times
  without moving the mouse: the box flips between the anchored and the
  pivot-centred scale at once. (The Qt suite drives `handleModifiers` directly;
  the real key path through `ImageView::modifierKeyChanged` needs a window
  manager to deliver the Alt key without the menu bar taking it.)
