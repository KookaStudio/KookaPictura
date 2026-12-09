# Tasks

## 1. Cursors

- [x] 1.1 Hand the hotspot to Qt in points on macOS (`cursor_detail::hotspotScale`), add `hotspotPixel` for tests, and route pixel hotspot reads in `tst_icon_assets` and `tst_type_tools` through it.
- [x] 1.2 Use the system cursors for the system shapes under the cocoa platform (`cursor_detail::usesPlatformCursor`).

## 2. Menu chrome

- [x] 2.1 Make menu command icons mask icons on macOS.
- [x] 2.2 Move the corner buttons to the Options bar's right edge when the menu bar is native (`placeMenuCorner`, `OptionsBar::setTrailingWidget`).

- [x] 2.3 Refuse key status for the floating Tools panel on macOS.
- [x] 2.4 Under cocoa, keep the UI size readout and commands as native Window menu rows.

- [x] 2.5 Re-fit the floating or docked Tools panel on a UI size change, build the Tools header at the current UI size, and fix the floating Tools panel to its grid's size.

- [x] 2.6 Reapply the bundled font over platform class fonts after each theme apply; rescale floating panel groups; left-align the Properties transform fields.

## 3. Workspace switcher

- [x] 3.1 Re-fit the switcher on every name change, at least the name plus its chevron padding.

## 4. Panel tab fonts and drags

- [x] 4.1 Re-apply the tab font on every application font change, in every panel group.
- [x] 4.2 Scale the corner button icons wherever the corner is hosted.
- [x] 4.3 End a panel drag on any release, or once the button is found up.
- [x] 4.4 Open the Preset Manager from panel menus after the menu closes.
- [x] 4.5 Bring a blocking dialog forward on a blocked click; re-activate Preset Manager after its file dialogs.

## 5. Tests and archive

- [x] 5.1 Qt Test cases for every scenario (see `test-plan.md`).
- [x] 5.2 Archive with `openspec archive macos-chrome-batch-2`.
