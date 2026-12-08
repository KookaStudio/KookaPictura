# Proposal: paths-panel-work-path-clipping

## Why

The Paths panel (`docs/02-ui-ux/panels/paths-panel.md`, PAN-003) ships rows,
Fill, Stroke and Load as Selection, but three CS6 features are missing (parity
gap PAN-13, issue #521). The Make Work Path button is a disabled stub. A saved
path cannot be designated a clipping path. The panel menu is transcribed but
every entry is disabled, so Panel Options (thumbnail size) cannot be reached.
The issue also says that paths are not saved to PSD. That is stale: resources
1025 and 2000-2997 are written since `codec/psd-path-resources`.

## What Changes

- **Make Work Path.** The selection is traced at 50 % coverage and fitted with
  cubic Béziers, with Tolerance (0.5-10 px, default 2) as the largest allowed
  distance from the traced outline. The result replaces the Work Path, becomes
  the active row, and drops the selection, all in one "Make Work Path" history
  state. The footer button uses the last tolerance; Alt-click and the panel
  menu open the Make Work Path dialog. Adobe's fitter is closed, so anchor
  placement is approximate.
- **Clipping Path.** The panel menu's Clipping Path… dialog picks a saved path
  (or None) and a Flatness (blank = device default, or 0.2-100 device pixels).
  The designation is document data: it is recorded as one "Clipping Path"
  history state, the designated row's name is drawn in bold, it follows a
  rename, and deleting the path clears it. PSD writes it as image resource
  2999 (Pascal name, 16.16 flatness, fill rule). EPS output already clips to
  it and now also sets the flatness.
- **Panel menu.** New Path…, Duplicate Path, Delete Path, Save Path…, Make Work
  Path…, Make Selection…, Fill Path…, Stroke Path…, Clipping Path… and Panel
  Options… are wired and enabled by panel state. Fill and Stroke Subpath stay
  disabled.
- **Panel Options.** Thumbnail Size None, Small, Medium or Large (default
  Medium) is an app-wide preference in the session store, like the Layers
  panel's.

Owner decisions (2026-12-07): Bézier curve fit; Clipping Path dialog with PSD
and EPS, TIFF output deferred to a follow-up issue; the full CS6 panel menu;
thumbnail size persisted app-wide.

## Capabilities

- ADDED `tools/make-work-path`: selection to Work Path conversion.
- ADDED `ui/paths-panel-menu`: the Paths panel menu and Panel Options.
- ADDED `ui/clipping-path-dialog`: designating the clipping path.
- MODIFIED `codec/psd-path-resources`: resource 2999 follows the document's
  designation instead of being kept verbatim.

## Impact

`crates/pictura-core/src/{lib.rs,path.rs,path/fit.rs}`,
`crates/pictura-select/src/trace_path.rs`,
`crates/pictura-codec/src/{path_resources.rs,read/merged.rs,save/eps.rs}`,
`crates/pictura-app/src/cxxqt_object/path_list{.rs,/imp.rs,/clipping.rs}`,
`crates/pictura-app/cpp/panels/paths_panel.{h,cpp}`,
`crates/pictura-app/cpp/panels/paths_panel_menu.cpp`,
`crates/pictura-app/cpp/{panel_host_build.cpp,session.h,session.cpp}`, a new Qt
suite `tst_paths_panel_menu`, `PARITY.md`, `ROADMAP.md` and the parity-gap
register.
