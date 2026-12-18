# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_dialog_toolbar` | Inspect the toolbar and use working tools. | All tools and rotate buttons are enabled and update preview/tool state. | `tst_acr_dialog::toolbarExposesAllCameraRawTools`, `tst_acr_dialog::zoomHandSamplerAndWhiteBalanceToolsActOnPreview` |
| `raw_dialog_presets_snapshots` | Apply a preset, save a snapshot, reset and restore. | Settings and controls follow. | `tst_acr_dialog::presetsApplyAndSnapshotsRestore` |
| `raw_dialog_tab_strip` | Open the dialog and inspect tabs. | Eleven icon tabs include Transform, Presets and Snapshots. | `tst_acr_dialog::dialogShowsEveryTab` |
| `raw_dialog_panel_scroll` | Construct a tiny dialog with a scroll area. | Panel stack is in the scroll area. | `tst_acr_dialog::initialSizeFollowsMainWindowAndFitsScreen` |
| `raw_dialog_tool_state_round_trip` | Encode/decode the tool state through Rust and C++. | All fields survive. | `tst_acr_dialog::toolStateRoundTripsPkOp`, `pictura-core::tools_round_trip_through_text`, `pictura-codec::tool_state_round_trips_through_text_and_fltr` |
| `raw_dialog_geometry_tools` | Apply rotation, crop, straighten in preview/develop. | Output dimensions and pixels follow geometry. | `pictura-adjust::geometry_rotation_crop_and_straighten_resize`, `pictura-app::develop_applies_tool_geometry_and_local_tools` |
| `raw_dialog_local_tools` | Apply brush, spot, red-eye, graduated/radial edits. | Targeted pixels change only. | `pictura-adjust::local_brush_edits_only_its_region`, `pictura-adjust::spots_and_red_eye_edit_their_targets`, `tst_acr_dialog::remainingToolsStoreEditsAndGeometry` |
| `raw_dialog_targeted_adjustment` | Drag TAT on Tone Curve. | Tone Curve slider changes. | `tst_acr_dialog::remainingToolsStoreEditsAndGeometry` |
| `raw_dialog_transform_before_after` | Change perspective and toggle Preview. | Perspective changes pixels; display switches before/current. | `tst_acr_dialog::transformAndBeforeAfterControls`, `pictura-adjust::perspective_transform_changes_pixels_and_is_identity_at_zero` |
| `raw_tools_pk_op_round_trip` | Round-trip tools through text, Fltr and XMP. | Same RawTools state. | `pictura-codec::tool_state_round_trips_through_text_and_fltr`, `pictura-core::tools_round_trip_through_text` |
