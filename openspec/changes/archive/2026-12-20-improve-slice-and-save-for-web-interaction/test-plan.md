# Test plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| [slice_tool_styles] | Change style, set dimensions, and draw slices. | Normal disables dimensions, aspect ratio constrains drag, and fixed size uses exact pixels. | tst_view_menu::sliceToolbarStyles, tst_tool_options_persistence::everyToolOptionsKeyRoundTrips |
| [slice_tool_guides] | Create two guides over existing slices, generate slices, and undo. | A guide grid replaces the slices in one undoable edit. | tst_view_menu::sliceToolbarGuides |
| [sfw_async_preview] | On a large sliced image, issue rapid settings and slice changes. | The controls update immediately, stale palettes are unavailable, and the final exact pane and export use the latest settings. | tst_save_for_web::largePreviewUsesLatestSelection |
| [sfw_dialog_launch] | Open Save for Web from the command registry. | The label and dialog title match and the parent-blocking route uses no native modal backdrop. | tst_save_for_web::commandUsesUndimmedDialog |
| Drawing and undoing a slice | Draw a Normal slice, click, and undo. | Only the drag creates a slice. | tst_view_menu::sliceToolbarStyles |
| The overlay follows the tool | Toggle Show Slices and switch tools. | Showing slices preserves the overlay. | tst_view_menu::sliceVisibility |
| [slice_show_default_off] | Open a document with default visibility. | The overlay starts hidden. | tst_view_menu::slicesHiddenByDefault |
| [slice_show_off] | Turn Show Slices or Extras off. | The overlay is hidden. | tst_view_menu::sliceVisibility |
| [slice_show_persist] | Save the View state and reopen. | Slices remain hidden. | tst_view_menu::sliceVisibility |
| Optimise, resize, save, remember | Change format and size, save, and reopen. | Export and persisted settings match. | tst_save_for_web::formats, tst_save_for_web::sizePresetsSaveAndDone |
| [sfw-dialog-surfaces] | Switch format and comparison pane. | Matching settings and Color Table are visible. | tst_save_for_web::dialogSurfaces |
