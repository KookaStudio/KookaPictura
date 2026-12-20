# Tasks

## 1. Tests

- [x] 1.1 Write `pictura-app` Rust tests for thumbnail downscaling, unsupported/missing files and PSD/PNG metadata rows.
- [x] 1.2 Write `tst_files_panel` Qt tests for the menu surface, navigation, errors, thumbnails, sort/filter, stale results, cache limit, large folder, preview/metadata, actions, drag payload, context menu, favorites and preferences.
- [x] 1.3 Add preference round-trip coverage for the four browser preferences.

## 2. Engine and bridge

- [x] 2.1 Add `cxxqt_object::browser` with reduced-size thumbnail and read-only metadata decoding over the existing codec/import paths.
- [x] 2.2 Expose `browser_thumbnail` and `browser_metadata` through the app runtime bridge and update the verb manifest.
- [x] 2.3 Add `browserStartLocation`, `browserFavorites`, `thumbnailSize` and `thumbnailCacheLimit` to the Rust preference schema and C++ preference fields.

## 3. App integration

- [x] 3.1 Add `FilesModel` and `FileFilterProxyModel` with async scan, lazy thumbnails, generation guard and LRU cache.
- [x] 3.2 Add `FilesPanel` with favorites sidebar, folder tree, path bar, grid, preview, metadata, sort/filter/size controls, context menu and drag payload.
- [x] 3.3 Add `window.panels.files`, register the panel in `PanelHost`, wire open/place/smart-object/reveal hooks and update the command catalogue/goldens/public docs.

## 4. Integration

- [x] 4.1 Update `PARITY.md`, `ROADMAP.md` and `docs/dev/doc-code-parity-gaps.md`.
- [x] 4.2 Build, run tests and gates, validate OpenSpec, archive the change.
