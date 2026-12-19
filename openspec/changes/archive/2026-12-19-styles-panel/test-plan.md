# Test plan

Engine behaviour (codec writer, style merge, defaults, thumbnails) is covered
by Rust tests. Panel behaviour is covered by `tst_styles_panel`, which drives a
real main window offscreen. CS6 interoperability needs Photoshop and stays
manual.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `asl_codec_export` | Write two styles, one with an embedded pattern, as `.asl`; decode it. | Same order, names, `Lefx`; record lengths are multiples of 4; pattern decodes. | `pictura-codec::asl_export_round_trips` |
| `asl_codec_export_shared_patterns` | Write two styles that carry the same pattern. | Patterns block holds it once. | `pictura-codec::asl_export_writes_shared_patterns_once` |
| `asl_codec_export_limits` | Write a styles library holding a swatch entry. | Diagnostic names the entry; no bytes. | `pictura-codec::asl_export_reports_non_style_entries` |
| `sty_toggle` | Trigger `window.panels.styles` twice. | Panel shown and checked, then hidden. | `tst_styles_panel::windowCommandToggles` |
| `sty_list_thumbnails` | Load presets; inspect the list. | One row per preset in order, non-blank thumbnails, names; thumbnails differ from an unstyled square. | `tst_styles_panel::listsPresetsWithThumbnails`, `pictura-app::style_thumbnail_shows_the_effects` |
| `sty_display_modes` | Pick each display mode. | View mode, icon size and text change; menu check follows. | `tst_styles_panel::displayModesChangePresentation` |
| `sty_apply_replace` | Select two pixel layers (one with Stroke); click a Drop Shadow style. | Both carry only the Drop Shadow; one "Apply Style" state. | `tst_styles_panel::clickReplacesOnSelectedLayers`, `pictura-app::style_replace_drops_other_effects` |
| `sty_apply_append` | Shift-click a Drop Shadow style on a stroked layer. | Stroke and Drop Shadow both present. | `tst_styles_panel::shiftClickAppends`, `pictura-app::style_append_keeps_other_effects` |
| `sty_apply_refused` | Select only the background; click a style. | Document and history unchanged. | `tst_styles_panel::backgroundTakesNoStyle`, `pictura-app::style_apply_refuses_background` |
| `sty_apply_pattern` | Apply a style whose Pattern Overlay references a carried pattern. | Pattern in document; overlay references it. | `pictura-app::style_apply_embeds_carried_patterns` |
| `sty_drag_layers_row` | Deliver a style drop on an unselected pixel layer's row. | That layer styled; selection unchanged. | `tst_styles_panel::dropOnLayersRowApplies` |
| `sty_drag_canvas` | Deliver a style drop on canvas pixels of a layer. | That layer styled. | `tst_styles_panel::dropOnCanvasAppliesToLayerUnderPointer` |
| `sty_drag_refused` | Deliver a style drop on the background row. | Drop ignored; document unchanged. | `tst_styles_panel::dropOnBackgroundRowRefused` |
| `sty_create` | Style a layer; Create New Style "Mine"; apply to another layer. | List ends with "Mine"; same Drop Shadow on the other layer. | `tst_styles_panel::createCapturesActiveLayerStyle` |
| `sty_create_disabled` | Activate an unstyled layer. | Footer button and menu entry disabled. | `tst_styles_panel::createNeedsAStyledLayer` |
| `sty_clear` | Clear Style on a styled selected layer. | No effects; one history state. | `tst_styles_panel::clearStyleRemovesEffects` |
| `sty_rename_delete` | Rename by double-click; delete by footer and by Alt-click. | Store shows new name, deleted rows gone. | `tst_styles_panel::renameAndDeleteChangeSharedList` |
| `sty_save_asl` | Save list as `.asl`; Replace from it. | Same names and order; styles apply the same. | `tst_styles_panel::saveStylesWritesAsl`, `pictura-app::styles_set_round_trips_through_asl` |
| `sty_defaults` | Fresh list; Reset with Replace. | Default set present; each has an effect and applies. | `tst_styles_panel::defaultSetShipsAndResets`, `pictura-app::builtin_styles_each_carry_an_effect` |
| `sty_library_menu` | Put an `.asl` in the user Styles folder; open the menu. | Menu ends with that library offering Append and Replace. | `tst_styles_panel::discoveredLibrariesListed` |
| `sty_asl_photoshop` | Save Styles as `.asl`, load it in Photoshop CS6 and apply each style. | Same names; effects look the same. | manual: needs Photoshop CS6, which is not available to automation |
