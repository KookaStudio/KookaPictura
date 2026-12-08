# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| The move-preview base equals a full composite with the layer hidden | Start a Move preview on a document with a pixel layer and compare the returned base with a full composite of the document with that layer hidden. | The base is byte-identical to the hidden-layer composite. | `pictura-app::move_preview_base_equals_full_composite_with_layer_hidden` |
| The preview start does not composite the whole document | Start a Move preview on a small document and inspect the base region and the untouched stored composite. | Only the moved layer's rectangle is composited; the stored composite and cached canvas are unchanged. | `pictura-app::move_preview_region_guards_empty_and_missing_composite` |
| A stale cached image is not used for the preview base | Mark the display dirty with a region refresh, then start a Move preview. | The base comes from the document composite and equals a full composite with the layer hidden. | `pictura-app::move_preview_base_equals_full_composite_with_layer_hidden` |
| A non-Normal moving layer keeps its blend for the drag | Put a Multiply layer over a mid-grey backdrop, drag it, and compare the moving image with the compositor's result for the translated document. | The moving pixels are blended with Multiply and the layer opacity at their destination for the whole drag, and the release commits the same result. | `pictura-app::a_multiply_layer_previews_over_the_backdrop_at_the_drag_offset`, `pictura-app::the_first_frame_matches_the_unmoved_composite`, `pictura-app::a_normal_layer_has_no_blend_preview`, `pictura-app::a_layer_dragged_off_the_canvas_clips_to_the_document`, `tst_move_feedback::movedLayerKeepsItsBlendMode` |

## Verification record

- `cargo test -p pictura_app blend_preview`: 4 passed.
- `cargo test -p pictura_app --lib`: 1201 passed, 2 failed
  (`cxxqt_object::tiles::tests::the_display_cache_drops_on_request` and
  `the_view_holds_only_the_tiles_it_built`); both pass in isolation, so they are
  the known parallel tile-counter flakes, not this change.
- `cargo clippy -p pictura_app --all-targets -- -D warnings`: passed.
- `cargo fmt --all -- --check`: passed.
- `cmake --build build --target tst_driver_paint`: passed;
  `ctest -R '^tst_move_feedback'`: 1/1 passed, including
  `movedLayerKeepsItsBlendMode`.
- `openspec validate --all --strict`: passed.
- `scripts/check-file-size.sh`: passed. `python3 scripts/check-test-plan.py`:
  passed.
