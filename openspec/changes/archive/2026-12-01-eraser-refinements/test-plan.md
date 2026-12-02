# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| eraser_edge | Dab over a known sampled-background/foreground mixture. | Remaining alpha decreases and background contamination decreases; channels bounded. | `pictura-paint::background_edge_extracts_sampled_colour` |
| eraser_edge_protect | Dab with protected foreground and selection/footprint boundaries. | Protected and untouched pixels remain byte-identical. | `pictura-paint::background_edge_respects_protection_and_bounds`, `pictura-paint::background_extraction_respects_selection`, `pictura-paint::background_extraction_feathered_selection_blends_premultiplied`, `pictura-paint::background_feathered_selection_clips_overlapping_dabs_once` |
| eraser_size_pose | Apply pressure and wheel sequences to independent size control. | Footprints follow selected input and tolerance remains independent. | `pictura-paint::background_size_tracks_pose`, `pictura-paint::background_controls_reach_stroke_dabs` |
| eraser_tolerance_pose | Apply pressure and wheel sequences to tolerance control. | Match range follows selected input and size remains independent. | `pictura-paint::background_tolerance_tracks_pose`, `pictura-paint::background_controls_reach_stroke_dabs` |
| eraser_pose_default | Compare Off and missing-pose mouse dabs with configured values. | Baseline footprint and tolerance are preserved. | `pictura-paint::background_pose_defaults` |
| eraser_wheel_event | Send supported zero and positive wheel events, then an unsupported event through the view and tool. | Dab size or tolerance follows supported values; unsupported input uses the configured value. | `tst_pointer_pressure::tabletWheelEvent`, `tst_tool_commit::tabletWheelDab` |
| eraser_tablet_hardware | On a pressure-capable tablet and airbrush wheel, draw while varying each selected control; repeat with a mouse. | Size and tolerance respond independently; mouse uses configured values. | manual: requires physical tablet and compatible airbrush wheel hardware |
| eraser_pose_options | Select each option, switch tools and return; exercise synthetic tablet input. | Both selections persist and affect the stroke. | `tst_tool_commit::tabletOptions` |
| magic_background | Run sync and async Background clicks, undo and redo. | One history state; pixels and layer identity restore in both directions. | `tst_tool_commit::magicBackground` |
| magic_noop | Run zero-effect sync/async clicks and cancel an async job. | Background, pixels and history unchanged. | `tst_tool_commit::magicNoopAndCancel`, `tst_tool_commit::aCancelledMagicEraserJobChangesNothing` |
| magic_locked | Erase an ordinary transparency-locked layer. | Background colour replaces pixels without reducing alpha. | `pictura-paint::the_magic_eraser_fills_a_locked_layer_with_the_background_colour` |

Additional regressions: `tst_pointer_pressure::tabletWheelEvent` checks mouse reset and ordinary wheel isolation; `tst_tool_commit::ordinaryEraserIgnoresTabletPose` checks the ordinary Eraser.
