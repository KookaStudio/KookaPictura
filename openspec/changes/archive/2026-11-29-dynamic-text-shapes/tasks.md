# Tasks

## Tests

- [x] Rust: `dynamic_preset_paths`, `dynamic_fit_fills_path`, `dynamic_position_offsets`, `dynamic_reverse_flips_direction`, `dynamic_transform_refits`, `dynamic_survives_save_and_open` (pictura-render `type_dynamic`)
- [x] Rust: `dynamic_text_descriptor_round_trips`, `closed_on_path_frame_reopens_closed` (pictura-codec)
- [x] Qt: new `tst_dynamic_text` suite with every case named in `test-plan.md`, registered in `cpp/tests/CMakeLists.txt`

## Engine

- [x] `pictura-core`: `DynamicText`, `DynamicShape`, `DynamicPosition`; `TextPath::dynamic` at every construction site; `Subpath::reversed`
- [x] `pictura-codec`: `picturaDynamicText` in the text descriptor; `decode_dynamic_text`; closed `TextFrameSet` curves reopen closed
- [x] `pictura-render`: `type_dynamic.rs` (preset paths, `fit_dynamic`, `apply_dynamic`); `type_path.rs` reverse, position offset and fitted size; `type_content` fits before authoring; `type_layer_spec` decodes the settings; `transform_type_layer` skips the size scale for dynamic type; `path_hit_at` takes extra subpaths

## App

- [x] Bridge: dynamic fields on `TypeSetting` (`text_path`, `placement_setting`, defaults); `type_tools/dynamic.rs` with `type_dynamic_commit`; `type_path_at` passes the selected shape layer's paths
- [x] C++: `type_api` wrappers; options-bar Dynamic Text menu button and frame wiring; `panels/properties_dynamic_text.{h,cpp}` hosted by the Properties layer page; Character panel size gate; CMake

## Close-out

- [x] `ROADMAP.md` (#1519 ticked, Block and Type Path editing follow-ups linked), `PARITY.md` (P-TYP-16 and totals), `docs/dev/doc-code-parity-gaps.md` if listed, `docs/dev/STATE.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
