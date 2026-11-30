# Tasks

## Tests

- [x] Rust: `type_path_edit_keeps_its_form`, `type_path_edit_refits_dynamic`, `type_path_edit_reflows_area`, `path_layout_honours_end_marker`, `type_path_markers_sit_on_the_path`, `flip_reverses_and_swaps_markers`, `edited_type_path_survives_save_and_open` (pictura-render `type_path_edit`), `dynamic_fit_spans_markers` (pictura-render `type_dynamic`)
- [x] Rust: `type_path_end_and_flip_round_trip` (pictura-codec)
- [x] Qt: `tst_type_path_edit` (Type Path row, anchor, handle, whole-path, Pen, Dynamic refit, start and end markers, flip, save and reopen)

## Engine

- [x] `pictura-core`: `TextPath::end`, `TextPath::flip`, `TextPath::reversed`
- [x] `pictura-codec`: end fraction in `TextRange`, flip in path-data key `7`, both read back
- [x] `pictura-render`: `run` (start and end) in layout, caret, guide, and `fit_dynamic`; `travel` reverses on flip XOR Reverse Direction; `type_path_edit.rs` (`edit_type_path`, `type_path_markers`, `flip_type_path`, `move_type_path_marker`); Free Transform scales `end`; flip and Reverse Direction hand over in `apply_dynamic` and on read

## App

- [x] Bridge: `layer_target` resolves path-type layers; `path` and `edit_target_with` read and re-set the Type Path; `PathRestore::TypeLayer`; path operations and Free Transform Path refuse it; `path_target_is_type`, `type_path_marker_points`, `type_path_marker_drag`; `TypeSetting` carries `path_has_end`, `path_end`, `path_flip`
- [x] C++: Paths panel `<layer> Type Path` row; Path and Direct Selection marker press, drag, commit, and overlay ticks; `TypeFrame` keeps the end and flip

## Close-out

- [x] `ROADMAP.md` (#1684 ticked), `PARITY.md` (P-TYP-03 note and tracking; no row or total change), `docs/dev/STATE.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
