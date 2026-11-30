# Tasks

## Tests

- [x] Rust: `block_apply_takes_the_layer_rect`, `block_lines_fill_the_box`, `block_keeps_hard_breaks`, `block_box_resize_refits`, `block_text_edit_refits`, `block_gaps_space_words_and_lines`, `block_transform_resizes_box`, `block_none_and_presets`, `block_caret_and_outline`, `block_survives_save_and_open` (pictura-render `type_block`)
- [x] Rust: `dynamic_block_descriptor_round_trips` (pictura-codec)
- [x] Qt: `tst_dynamic_text::optionsMenuAppliesBlock`, `blockTypingRefits`, `blockPropertiesGaps`, `blockTransformRefits`

## Engine

- [x] `pictura-core`: `DynamicBlock`; `TypeSpec::block` at every construction site
- [x] `pictura-codec`: shape 5 with `wordGap` / `lineGap` in `picturaDynamicText`; `decode_dynamic_block`
- [x] `pictura-render`: `type_block.rs` (break, fit, layout, render, caret, outline, `apply_block`); dispatch in render, caret, baselines, overflow, outline; `fit_dynamic` stores the smallest line size; `type_layer_spec` decodes Block; `transform_type_layer` (moved to its own file) resizes a Block box; `apply_dynamic` clears Block

## App

- [x] Bridge: `block_word_gap` / `block_line_gap` on `TypeSetting`, shape 5; `type_dynamic_commit` takes the gaps
- [x] C++: `type_api` gaps; Block in `dynamicTextShapeLabels`, options-bar enablement for horizontal type; Word Gap / Line Gap in `DynamicTextSection`; `TypeFrame` carries the gaps

## Close-out

- [x] `ROADMAP.md` (#1683 ticked), `PARITY.md` (P-TYP-20 and totals), `docs/dev/STATE.md`
- [x] `openspec validate --all --strict`, `scripts/check-test-plan.py`, then archive the change
