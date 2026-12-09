# Proposal

## Why

A floating document window carries only a title and a close control. Unlike the
CS6 document window in the reference screenshot, it has no minimize or maximize
button and no per-window status bar, so the magnification and the document-size
readout live only in the application footer, away from the window the user is
working in (#1771).

## What Changes

- The floating window header gains a minimize control and a maximize control,
  before the close control.
- Minimize collapses the window to its header strip, at the same top-left, and
  restores the previous geometry when activated again.
- Maximize fills the document area and restores the previous geometry when
  activated again.
- The floating window gains a bottom status bar with an editable magnification
  field and a `Doc: <used>/<limit>` document-sizes readout.
- Committing the field's percentage sets that window's zoom about the canvas
  centre; the field and readout follow the window's zoom and the document's
  size.
- Tabbed windows, tile panes, and the application status bar are unchanged.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/document-windows`: adds the floating window's minimize and maximize
  controls and its per-window status bar.

## Impact

- Changes `crates/pictura-app/cpp/document_float_window.{h,cpp}`,
  `document_registry.cpp`, `document_registry_windows.cpp`,
  `status_readouts.{h,cpp}`, `panels/info_panel.cpp`, and `theme.cpp`.
- Adds the `window.minimize`, `window.maximize`, and `window.restore` icons to
  `assets/icons`, `assets/icons/app-map.json`, and `assets/pictura.qrc`.
- Adds the Qt Test suite `tst_document_float_chrome` and registers it under the
  `document` driver.
- Updates `PARITY.md` and `ROADMAP.md`.
- No engine, bridge, document-format, or dependency changes.
