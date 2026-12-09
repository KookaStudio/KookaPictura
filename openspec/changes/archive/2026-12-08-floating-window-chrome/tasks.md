# Tasks

## 1. Tests

- [x] 1.1 Add `tst_document_float_chrome::floatIsItsOwnWindow`, `minimizeSendsToTaskbar`, `maximizeFillsScreenAndRestores`, `statusZoomFollowsAndDrivesTheWindow`, `statusShowsDocumentSizes`, `newImageOpensAsTabInActiveFloat`, and `openedFileJoinsActiveFloat`.
- [x] 1.2 Register `tst_document_float_chrome` under the `document` driver in `crates/pictura-app/cpp/tests/CMakeLists.txt`.

## 2. Assets and theme

- [x] 2.1 Add the `window.minimize`, `window.maximize`, and `window.restore` SVGs and list them in `assets/icons/app-map.json` and `assets/pictura.qrc`.
- [x] 2.2 Style `documentFloatMinimize`, `documentFloatMaximize`, and `documentFloatStatusBar` in `theme.cpp`.

## 3. Implementation

- [x] 3.1 Add the header buttons, the taskbar minimize, the screen maximize, the tab strip, and the status bar to `DocumentFloatWindow`.
- [x] 3.2 Add `documentSizesText` to `status_readouts` and use it from `InfoPanel`.
- [x] 3.3 Wire the tab hosting, the zoom commit, and the status readout in the document registry.

## 4. Trackers and verification

- [x] 4.1 Update the `PARITY.md` and `ROADMAP.md` rows.
- [x] 4.2 Build the shell and run `tst_document_float_chrome`.
- [x] 4.3 Run `openspec validate --all --strict`, `check-icon-provenance.py`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 4.4 Archive the change.
