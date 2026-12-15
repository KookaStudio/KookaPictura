# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sfsh_append` | Select a Smart Object, Image > Adjustments > Shadows/Highlights…, set Shadows 60, OK; then Edit > Undo | One "Shadows/Highlights" row; the source is unchanged; undo removes the row | `pictura-app::shadow_highlight_commit_appends_a_smart_filter`, `tst_smart_filter_apply::shadowHighlightAppendsSmartFilter` |
| `sfsh_mask` | Make a selection, apply Shadows/Highlights to a Smart Object | The Smart Filters row shows a mask equal to the selection | `pictura-app::shadow_highlight_commit_takes_the_selection_as_mask` |
| `sfsh_preview` | Open Shadows/Highlights on a Smart Object, drag a slider, Cancel | The canvas previews the change; Cancel leaves no row and the source unchanged | `pictura-app::shadow_highlight_preview_then_cancel_restores` |
| `sfsh_menu` | Select a Smart Object in an 8-bpc document, open Image > Adjustments; convert to 32 bpc | Shadows/Highlights is enabled and Levels is greyed out; at 32 bpc Shadows/Highlights is greyed out | `tst_smart_filter_apply::shadowHighlightEnabledOnSmartObject` |
| `sfsh_slots_round_trip` | (engine) Convert parameters to slots and back; feed short and out-of-range slots | Same parameters; bad slots refused | `pictura-core::shadows_highlights_slots_round_trip` |
| `sfsh_render_matches` | (engine) Render a record over a buffer with transparency | Same pixels as the destructive command; named "Shadows/Highlights" | `pictura-render::shadow_highlight_record_matches_destructive_apply` |
| `sfsh_undecodable` | (engine) Decode a short adjustment step, and a gallery record with an adjustment step | Neither decodes | `pictura-render::bad_adjustment_step_is_undecodable` |
| `sfsh_reedit_kind` | Right-click a Shadows/Highlights row | Edit Smart Filter… is enabled; the dialog prefill reads back the stored values | `pictura-app::edit_kind_reports_an_adjustment_step` |
| `sfsh_reedit_commit` | Apply Shadows/Highlights then Gaussian Blur; double-click the Shadows/Highlights row, change a value, OK | Two rows in the same order; the lower has the new value | `pictura-app::shadow_highlight_edit_commit_replaces_in_place` |
| `sfsh_reedit_dialog` | Double-click a Shadows/Highlights row, OK | The dialog opens with the stored amounts; still one row | `tst_smart_filter_apply::doubleClickReopensShadowHighlightDialog` |
| `sfa_excluded_disabled` | Select a Smart Object, open the Filter menu | Liquify, Vanishing Point, Lens Blur, Displace greyed; Gaussian Blur, Adaptive Wide Angle enabled | `pictura-filters::smart_capable_excludes_cs6_list`, `pictura-filters::resource_kinds_are_not_smart_capable`, `tst_smart_filter_apply::excludedFiltersDisabledOnSmartObject` |
| `sfa_adjustments_disabled` | Select a Smart Object, then the Background | Invert greyed on the Smart Object, enabled on the Background | `tst_smart_filter_apply::adjustmentsDisabledOnSmartObject` |
| Shadows/Highlights Smart Filter by hand | In `./build/pictura`, apply Shadows/Highlights to a Smart Object with More Options open, toggle the row's eye, save, reopen, double-click the row | Eye toggles the effect; after reopen the row renders the same and the dialog opens with the saved values | manual: the full dialog with More Options and a save/reopen round-trip through the real file dialog are not driven offscreen |
