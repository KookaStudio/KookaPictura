## Context

The application's panels are content widgets hosted in `PanelColumn` groups
rather than `QDockWidget`s, so the Files panel follows that existing host
instead of introducing a separate dock. `PanelHost` already owns panel
registration, the Window > Panels toggles and workspace layout, and the frame
already owns document opening, placing and OS URL opening.

## Decisions

- **C++ model/view over a Rust codec edge.** Folder scanning, sorting, filtering,
  thumbnail job scheduling, LRU eviction and preview loading live in the Qt
  shell (`FilesModel`, `FileFilterProxyModel`, `FilesPanel`). The Rust
  `cxxqt_object::browser` module exposes only two free verbs: `browser_thumbnail`
  returns a reduced RGBA `QImage` through the existing codec/import pipeline
  (PSD/PSB via `read_psd_lazy` with the merged preview when available, rasters
  via `decode_import`), and `browser_metadata` returns read-only
  `"Label\tValue"` rows from PSD resources or raster JPEG/TIFF resources.
- **Async, generation-guarded work.** `FilesModel` owns a private
  `QThreadPool` (4 workers); `FilesPanel` owns a 2-worker pool for preview and
  metadata. Every folder change bumps an atomic generation; scan and thumbnail
  completions from older generations are dropped. Destructors clear and wait
  for their pools before teardown.
- **LRU cache keyed by `(path, mtime, size, thumbnail_size)`.** Thumbnails are
  stored as `QImage`; eviction runs on insert and when the limit changes.
  `thumbnailCacheLimit <= 0` means unlimited.
- **Drag and drop reuses the existing router.** The model exposes
  `text/uri-list` URLs for selected entries; dropping on a canvas already runs
  the File > Place sequence and dropping elsewhere opens documents through
  `FileDropRouter`.
- **Panel host integration.** `FilesPanel` emits open/place/smart-object/reveal
  signals; `PanelHost::Hooks` forwards them to `PicturaMainWindow`'s existing
  `openUserPaths`, `placeDocuments`, `startOpenAsSmartObjectPath` and
  `openExternalUrl`. The panel starts hidden in the overflow group and is
  reachable from `Window > Panels > Files`.
- **Preferences.** Four schema fields are added under `[browser]`
  (`browserStartLocation`, `browserFavorites`, `thumbnailSize`,
  `thumbnailCacheLimit`); the panel saves each change with the existing
  `loadPreferences`/`savePreferences` diff path so the session save does not
  clobber them.

## Risks / Trade-offs

- Thumbnail decoding of large PSD/PSB files still parses the document and
  materialises the merged preview before downscaling; the cache and worker pool
  keep this off the UI thread, and raster reduced-decode is not available in the
  codec yet.
- The panel has no Bridge/cloud/network integration by design; Mini Bridge menu
  entries remain absent rather than emulated.
- Rating sorting is present in the model but all files report rating 0 because
  metadata editing is read-only in v1.

## Rollback

Remove `files_model.*`, `files_panel.*`, the `browser` Rust module and the two
bridge verbs, the four preference fields, `window.panels.files` and its golden
rows, the `tst_files_panel` suite and the tracker updates. No persisted document
or format data changes.
