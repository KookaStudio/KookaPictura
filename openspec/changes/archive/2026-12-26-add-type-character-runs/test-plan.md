# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `tcr_size` | Double-click the middle word, set 96, commit | Only it is 96; one state | `tst_type_character_runs::resizesOnlyTheSelectedWord` |
| `tcr_attributes` | Set font, color, tracking, underline on a word | Only it changes; size kept | `tst_type_character_runs::attributesApplyToTheSelection` |
| `tcr_caret` | Set a size at a caret, type | New text has the size | `tst_type_character_runs::caretStylesTypedText` |
| `tcr_layer` | Set a color on a mixed layer with no session | All take it; sizes kept | `tst_type_character_runs::layerChangeKeepsOtherDifferences` |
| `tcr_mixed_field` | Select across two sizes, focus and leave the field | Blank size, shown color, no change | `tst_type_character_runs::mixedFieldsAreBlank` |
| `tcr_edit` | Splice text around and inside a styled word | Styles follow; lengths match | `tst_type_character_runs::runsFollowEdits` |
| `tcr_metrics` | Lay out 24 px text with a 96 px word and a second line | Largest metrics; one baseline; each line its own leading below | `pictura-render::mixed_line_uses_its_largest_run` |
| `tcr_wrap` | Enlarge a word in a box | Breaks by run widths; ink inside | `pictura-render::mixed_text_wraps_by_run_widths` |
| `tcr_caret_stops` | Read stops for mixed text with an emoji | One per UTF-16 boundary, at the pens | `pictura-render::mixed_caret_stops_match_the_pens` |
| `tcr_uniform` | Split text into equal runs | Same pixels and bytes | `pictura-render::equal_runs_are_one_style` |
| `tcr_psd` | Save and reopen three runs | Same runs, text, pixels | `pictura-render::mixed_runs_survive_a_psd_round_trip` |
| `tcr_import` | Edit one run of an imported layer | Other run and unknown keys kept | `pictura-codec::editing_one_run_keeps_the_others` |
| `tcr_history` | Resize a word, undo, redo, replay | Runs match at each step | `tst_type_character_runs::undoAndActionsKeepRuns` |
| `tcr_single_style` | Resize a selected character of vertical type | All text resizes | `tst_type_character_runs::verticalTypeKeepsOneStyle` |
| `tcr_font_style` | Pick a style one of two families lacks | The other keeps Regular | `tst_type_character_runs::fontStyleStaysWithinEachFamily` |
| `tcr_fill` | Apply a swatch to a mixed layer | All take the color; sizes kept | `tst_type_character_runs::swatchFillsEveryRun` |
| `tcr_menu_toggle` | Choose Swash twice when only the first word has it | On for all, then off | `tst_type_character_runs::menuToggleTurnsOnForAll` |
| `tcr_style_edit` | Redefine and rename the applied style | Every run takes the change; sizes kept | `pictura-render::a_redefined_style_restyles_every_run`, `pictura-render::a_redefined_style_leaves_manual_formatting`, `pictura-render::a_restyled_run_names_its_new_face` |
| `tcr_replace` | Replace two words around a styled one, then the styled one | Styles stay with their text | `pictura-render::replaced_text_keeps_the_styles_around_it` |
| `tcr_replace_value` | Replace a bold value, its label, and two values at once | Values keep their own style | `pictura-render::a_replaced_value_keeps_its_style` |
| `tcr_replace_breaks` | Give the same text with each kind of line break | Same pixels | `pictura-render::every_line_break_paints_the_same` |
| `tcr_private` | Make one word bold, another Oldstyle; read back | Each keeps its own | `pictura-codec::runs_that_differ_only_in_private_attributes_read_back`, `tst_type_character_runs::fontStyleOfOneWordIsKept` |
| `tcr_warp` | Warp a mixed layer | One stored style | `pictura-render::warping_a_mixed_layer_stores_the_one_style_it_shows` |
| An unmodeled key survives a re-set | Re-set a one-run layer that carries an unknown key | Key and value kept | `pictura-codec::re_author_preserves_unmodeled_keys_and_merges_the_model` |
| A layer without EngineData is authored complete | Author type from scratch | Full skeleton | `pictura-codec::no_existing_engine_data_authors_a_complete_skeleton` |
| A multi-run block keeps its runs | Re-set a two-run layer with one run edited | Two runs; the other unchanged | `pictura-codec::editing_one_run_keeps_the_others` |
| A multi-run block is re-authored to the model's single run | Re-set a two-run layer in one style | One run | `pictura-codec::one_style_replaces_several_runs` |
| `tout_path_bounds` | Trace a one-run layer | Within one pixel of the ink | `tst_type_menu::createWorkPath` |
| `tout_path_replaces` | Create two work paths, then undo | Undo restores the first | `tst_type_menu::createWorkPathReplaces` |
| `tout_path_no_outlines` | Try an outline-less face | Disabled; no state | `tst_type_menu::outlineRefusals` |
| `tout_warped` | Trace warped type | Follows the warp | `tst_type_menu::warpedOutlines` |
| `tout_onpath` | Trace type on a path | Follows the path | `tst_type_menu::onPathOutlines` |
| `tout_area` | Trace area type | Covers the laid-out glyphs | `tst_type_menu::areaOutlines` |
| CS6 comparison | Open a saved mixed layer in Photoshop CS6; compare runs and line spacing | Runs editable; spacing alike | manual: needs a Photoshop CS6 installation |
