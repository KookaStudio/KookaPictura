## Why

`docs/09-automation/mini-bridge.md` (`AUTO-014`) specifies Mini Bridge as a
Linux non-goal and proposes a native Files/Browser panel replacement covering
browse, preview, open and place. The parity-gap register (AUTO-9, #624) records
that no such panel exists; only `File > Browse…` and OS file-drop routing
shipped. `ROADMAP.md` tracks the Mini-Bridge replacement Files panel (#624).

## What Changes

- Add `Window > Panels > Files` (`window.panels.files`) hosting a native
  `FilesPanel`: favorites sidebar, folder tree, breadcrumb/path bar with
  back/forward/up, thumbnail grid, preview pane and read-only metadata pane.
- Add the Qt-free Rust browser edge in `pictura-app` for reduced-size thumbnails
  (PSD/PSB through the codec, rasters through the shared import path) and
  read-only EXIF/IPTC metadata rows.
- Generate thumbnails asynchronously on a bounded pool with generation guards
  so rapid folder switches drop stale results; keep an LRU cache bounded by the
  `thumbnailCacheLimit` preference.
- Add sort and live name filter over the loaded entries without re-reading
  pixels, and a thumbnail-size slider persisted as `thumbnailSize`.
- Route Open, Open As Smart Object, Place, Reveal in File Manager and drag-out
  (`text/uri-list`) through the existing document commands and drop router.
- Persist `browserStartLocation`, `browserFavorites`, `thumbnailSize` and
  `thumbnailCacheLimit` in the preference schema and C++ preference fields.
- Update `PARITY.md`, `ROADMAP.md` and the parity-gap register.

## Capabilities

### New Capabilities

- `ui/files-panel`: native Files panel surface, navigation, thumbnails, preview,
  metadata, open/place routing, drag payload, favorites and preferences.

## Impact

New C++ panel/model files under `crates/pictura-app/cpp/panels/`, a Rust browser
module and two bridge verbs, four preference fields, one catalogue command
(`window.panels.files`) and its generated header/golden updates, a Qt Test suite
(`tst_files_panel`) and Rust unit tests. No new third-party dependency, no PSD
format change and no Adobe Bridge/SwitchBoard emulation.
