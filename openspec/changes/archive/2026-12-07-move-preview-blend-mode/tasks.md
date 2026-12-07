# Tasks

## 1. Tests

- [x] 1.1 Add the Rust unit tests `a_multiply_layer_previews_over_the_backdrop_at_the_drag_offset`, `the_first_frame_matches_the_unmoved_composite`, `a_normal_layer_has_no_blend_preview`, and `a_layer_dragged_off_the_canvas_clips_to_the_document` covering the blend scenario.
- [x] 1.2 Add `tst_move_feedback::movedLayerKeepsItsBlendMode` covering the end-to-end drag and commit.
- [x] 1.3 Keep the existing move-preview tests green.

## 2. Implementation

- [x] 2.1 Add `blend_preview.rs`: cache the whole-document hidden backdrop and the moving layer as working-space pixel layers, and composite the destination rectangle per frame with the engine's blend.
- [x] 2.2 Add `moving_layer_buffer` and `hidden_composite_buffer` to `session/preview.rs`.
- [x] 2.3 Wire the blend preview into `compute_move_preview`/`follow_move_preview`, invalidate its cache, and expose the source-composition flag through the bridge.
- [x] 2.4 Draw a source-composited moving image in `ImageView` and pass the flag from the Move tool.

## 3. Verification

- [x] 3.1 Build the shell and run the Rust tests, `tst_move_feedback`, and the existing move/canvas suites.
- [x] 3.2 Run `cargo fmt --all`, `openspec validate --all --strict`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 3.3 Archive the change and update the verification record.
