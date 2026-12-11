# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `vm_defaults` | Start with an empty state home, create a document with the Move tool and open the View menu. | Every Show entry except Grid and Slices is checked, Grid and Slices are unchecked, samplers and Extras are on, every entry is a member, and the canvas draws no slice overlay. | `tst_view_menu::defaultsAndPersistence`, `tst_view_menu::slicesHiddenByDefault` |
| `vm_slices_reset` | Write a schema 12 session with `showSlices: true` and load it; turn Slices on, save and load again. | The first load has Slices off; the second keeps it on and is stored at schema 13. | `tst_session_store::olderSessionResetsSlicesOnce` |
| `vm_persist` | Hide Guides and Slices, show Grid, turn Extras off, uncheck Notes as a member, hide Count in Extended, save, restart. | Every value is restored and the menu checkmarks match. | `tst_view_menu::defaultsAndPersistence` |
| `vm_apply_all` | Open two documents and toggle Layer Edges off. | Both canvases stop drawing the outline and neither document gains a history state. | `tst_view_menu::defaultsAndPersistence` |
| `vm_apply_all_overlays` | Open two documents with user slices, notes and Count marks in Extended and turn Show > Slices, Show > Notes and Show > Count off. | Both canvases hide the overlays and neither document gains a history state. | `tst_view_menu::defaultsAndPersistence` |
| `vm_no_document` | Dispatch a Show command, Extras, All, None and a zoom preset with no document. | Each is disabled, nothing changes, and the stored state is unchanged. | `tst_view_menu::defaultsAndPersistence` |
| `vm_global_commands` | With no document, open Show Extra Options and toggle Lock Slices. | The window opens, the lock flips and persists, and document-scoped commands stay disabled. | `tst_view_menu::globalCommands` |
| `vm_open_later` | Change state, open another document, and hold the first open in flight with `setOpenDelayForTest` while toggling Show and Rulers. | The new canvas receives both toggles when it becomes ready. | `tst_view_menu::defaultsAndPersistence`, `tst_rulers_guides::togglesDuringLoadingDoNotCrash` |
| `vm_edition` | Open Show Extra Options in Standard and Extended. | Standard lists nine entries; Extended lists ten with Count; 3D Axis is absent in both. | `tst_edition_gating::editionGating` |
| Drawing and undoing a slice | Existing crop_group self-test steps. | The drag records one Slice state, the click none, and Undo restores the auto slice. | manual: covered by the crop_group self-test; the post-undo overlay is also asserted in `tst_view_menu::sliceVisibility` |
| The overlay follows the tool | With a user slice and Show > Slices turned on, select another tool, then leave the Slice tool. | The overlay stays visible. | `tst_view_menu::sliceVisibility` |
| `slice_show_default_off` | With an empty state home, open a document with the Move tool, then turn Show > Slices on. | The overlay starts hidden with the checkmark cleared; after the toggle it shows the single auto slice. | `tst_view_menu::slicesHiddenByDefault` |
| `slice_show_off` | Turn Show > Slices off with another tool active, on, then Extras off. | The overlay hides, returns, and hides again with the checkmark unchanged. | `tst_view_menu::sliceVisibility` |
| `slice_show_persist` | Turn Show > Slices off, save, reload, and open two documents. | Both canvases keep the overlay hidden with the checkmark cleared. | `tst_view_menu::sliceVisibility` |
