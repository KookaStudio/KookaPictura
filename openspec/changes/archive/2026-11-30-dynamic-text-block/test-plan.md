# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dtb_apply_menu` | Commit point type, make it current, choose Block from the options-bar menu, then undo | One "Dynamic Text" state; paragraph type reporting Block; Character size disabled; undo restores point type | `tst_dynamic_text::optionsMenuAppliesBlock` |
| `dtb_apply_box` | Apply Block to point, on-path, paragraph, and vertical type | Point and path type boxed on their old layer rect with no path; paragraph keeps its box; vertical refused | `pictura-render::block_apply_takes_the_layer_rect` |
| `dtb_fill` | Lay out a six-word sentence in a square box | Equal line widths ≤ box width; stack ≤ box height; one dimension within 1%; sizes differ | `pictura-render::block_lines_fill_the_box` |
| `dtb_hard_breaks` | Two one-word paragraphs in a wide box | Exactly two lines | `pictura-render::block_keeps_hard_breaks` |
| `dtb_resize` | Same text in a box, the 2× box, and a half-width double-height box | 2×: same breaks, sizes doubled; narrow: more lines | `pictura-render::block_box_resize_refits` |
| `dtb_edit` | Short text and the same text with more words in one box | The longer text's smallest size is smaller | `pictura-render::block_text_edit_refits` |
| `dtb_edit_app` | Reopen a Block layer with the Type tool, type more words, commit | Still Block; stored size smaller | `tst_dynamic_text::blockTypingRefits` |
| `dtb_gaps` | Two-word line with Word Gap 50; two paragraphs with Line Gap 20 | Second word starts 0.5·size after the first's advance; second line's top 0.2·its size below the first's descent | `pictura-render::block_gaps_space_words_and_lines` |
| `dtb_properties` | Type layer current; Shape Block, Word Gap 60, Line Gap 10 | One state per edit; gaps enabled, Position/Reverse disabled; layer reports Block 60/10 | `tst_dynamic_text::blockPropertiesGaps` |
| `dtb_transform` | Scale a Block layer 2× by 1× | Still Block, identity matrix, box twice as wide | `pictura-render::block_transform_resizes_box` |
| `dtb_transform_app` | Free Transform: drag bottom-right handle out by half the width and height | Still Block; box and stored size grow | `tst_dynamic_text::blockTransformRefits` |
| `dtb_leave` | Turn a Block layer None; turn it Circle | None: same box and size, no Block; Circle: on-path, as wide as the box, no Block | `pictura-render::block_none_and_presets` |
| `dtb_caret_outline` | Two paragraphs as Block: caret stops and outline paths | One stop per UTF-16 boundary; second paragraph's stops lower; outline spans the stack | `pictura-render::block_caret_and_outline` |
| `dtb_psd_roundtrip` | Add a Block layer (gaps 40/15), write the PSD, read it back | Block 40/15, same box, same stored size | `pictura-render::block_survives_save_and_open` |
| `dtb_psd_descriptor` | Author a Block spec, decode its text descriptor | `decode_dynamic_block` returns the gaps; `decode_dynamic_text` none | `pictura-codec::dynamic_block_descriptor_round_trips` |
| `dt_apply_circle` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::optionsMenuAppliesCircle` |
| `dt_on_path` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::onPathKeepsPath` |
| `dt_preset_paths` | Unchanged from #1519 | Unchanged | `pictura-render::dynamic_preset_paths` |
| `dt_switch_frame` | Unchanged from #1519 | Unchanged | `pictura-render::dynamic_switching_keeps_the_frame` |
| `dt_properties` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::propertiesSectionEdits` |
| `dt_properties_hidden` | Unchanged from #1519 | Unchanged | `tst_dynamic_text::propertiesSectionEdits` |
| Visual match to CC | Apply Block to the same sentence and box in Pictura and Photoshop 28 | Stacked lines of mixed size filling the box, CC-like | manual: no CC oracle; the break and fit are documented approximations |
| Photoshop CC interop | Save a Block layer, open it in Photoshop 28 | Plain paragraph type in the box at the smallest line size | manual: needs a licensed Photoshop 28; CC's Block keys are undocumented |
| Block box handles | Reopen a Block layer with the Type tool and drag a box handle | The lines reflow live and refit on commit | manual: the box-handle drag is covered by the engine refit test; a live-session drag is not driven offscreen |
| Properties look | Open the Dynamic Text section for Block in light and dark themes | Word Gap / Line Gap labelled with % and legible | manual: the offscreen suites check state, not appearance |
