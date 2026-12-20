# Test plan

Engine thumbnail and metadata behaviour is covered by `pictura-app` unit tests;
the Qt shell panel is covered by `tst_files_panel`, which drives a real main
window offscreen over temporary folders.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `files_panel_menu_entry` | Trigger `window.panels.files`, inspect panel children and all QAction texts. | Panel toggles visible/checked, all controls exist, no Mini Bridge action. | `tst_files_panel::menuAndSurface` |
| `files_panel_navigation` | Open at a configured start folder, navigate, type a path + Enter, use Up/Back/Forward. | Folder, path field and history follow each action. | `tst_files_panel::navigationAndStartLocation` |
| `files_panel_unreadable_folder` | Navigate to a missing folder, then a valid one. | Error shown inline, current folder unchanged, later navigation works. | `tst_files_panel::unreadableFolderReportsError` |
| `files_panel_thumbnails` | Request thumbnails for a PNG and unsupported file; check size and null fallbacks. | PNG thumbnail cached at/below configured edge; unsupported yields none. | `tst_files_panel::thumbnailsPreviewAndMetadata`, `pictura-app::thumbnail_downscales_to_the_requested_long_edge`, `pictura-app::thumbnail_is_empty_for_unsupported_or_missing_files` |
| `files_panel_psd_thumbnail` | Decode the PSD fixture for a thumbnail and read a pixel. | Image has document dimensions and valid opaque pixel data. | `pictura-app::thumbnail_psd_fixture_has_usable_pixels` |
| `files_panel_sort_filter` | Cache a thumbnail, filter, clear filter, change sort key/order. | Rows/order update; cache bytes unchanged. | `tst_files_panel::sortAndFilterKeepThumbnails` |
| `files_panel_rapid_switch` | Delay jobs, request a thumbnail in folder A, switch to B. | Only B entries remain; A thumbnail never enters cache. | `tst_files_panel::rapidFolderSwitchDropsStaleResults` |
| `files_panel_cache_limit` | Cache three thumbnails, set a one-and-a-half image limit, then zero. | Cache bytes stay within limit and at most one survives; zero keeps all. | `tst_files_panel::cacheLimitEvictsOldest` |
| `files_panel_large_folder` | Open a 400-file folder with a scan delay. | Navigation returns before scan; all 400 rows arrive. | `tst_files_panel::largeFolderScan` |
| `files_panel_preview_metadata` | Select a PNG and read preview/metadata; Rust PSD fixture metadata test. | Preview shown, Dimensions/Format rows present, PSD yields EXIF/IPTC rows. | `tst_files_panel::thumbnailsPreviewAndMetadata`, `pictura-app::metadata_rows_report_png_dimensions`, `pictura-app::metadata_rows_include_exif_and_iptc_for_psd` |
| `files_panel_open_place_actions` | Open a selected image through the panel, then invoke Place/Smart Object/Reveal. | Document opens through normal open path; signals carry the selected path. | `tst_files_panel::openAndPlaceActions` |
| `files_panel_keyboard_enter` | Select a grid item and press Return on the grid. | The file opens through the normal Open path. | `tst_files_panel::keyboardEnterOpensSelected` |
| `files_panel_drag_payload` | Export selected files via model `mimeData`; existing canvas drop test. | URLs are local files; canvas drop runs the Place sequence. | `tst_files_panel::dragPayloadCarriesFileUrls`, `tst_drop_place::dropReturnsBeforePlacing` |
| `files_panel_context_menu` | Build the grid context menu, check labels, trigger actions. | All six actions present and route to the matching signal. | `tst_files_panel::contextMenuActions` |
| `files_panel_preferences` | Save start/favorites/thumbnail/cache prefs, open panel, change size, relaunch. | Values restored and updated size persisted. | `tst_files_panel::preferencesPersistAcrossLaunch` |
| `files_panel_favorites` | Add and remove a favorite across a relaunch. | Favorites list and preference follow both changes. | `tst_files_panel::favoritesPersistAcrossLaunch` |
