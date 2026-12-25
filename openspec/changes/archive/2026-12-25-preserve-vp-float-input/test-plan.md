# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| vp_float_shortcut | Interrupt a float move and pan with Deselect, release and hover, undo. | View and restored float stay put. | `tst_vanishing_point_retouch::stagedFloatShortcutEndsDrag` |
| vp_float_strokes | Pause preview publication after Brush and Stamp drops. | Painting remains enabled. | `tst_vanishing_point_retouch::stagedFloatImplicitEdits` |
| vp_float_follow_up | Send a new drag or double-click before the first drop returns. | New marquee or whole plane is selected. | `tst_vanishing_point_retouch::stagedFloatFollowUp` |
| vp_float_noop | Hold a preview for an off-layer float and Alt-click it. | Preview publishes after release. | `tst_vanishing_point_retouch::stagedFloatNoOpKeepsPreview` |
