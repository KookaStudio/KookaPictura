# Proposal: paths-fill-stroke-dialogs

## Why

The Paths panel's Fill Path… and Stroke Path… rows (#521) act at once with
fixed settings: the foreground colour at Normal 100 %, and a round brush from
the Brush tool's options. In CS6 both open option dialogs, and Alt-clicking
the panel's Fill and Stroke buttons opens the same dialogs. Fill Subpath… and
Stroke Subpath… stay disabled. Edit > Fill's History source is also shown
disabled (issue #1764).

## What Changes

- **Fill Path / Fill Subpath dialog.** This reuses Edit > Fill's dialog
  (Contents, Custom Pattern, Mode, Opacity, Preserve Transparency) and adds a
  Rendering group: Feather Radius (0-250 px) and Anti-alias. Fill Subpath
  fills only the subpaths selected with the Path Selection or Direct
  Selection tool.
- **Stroke Path / Stroke Subpath dialog.** A Tool list offers Pencil, Brush,
  Eraser, Background Eraser, Clone Stamp, Pattern Stamp, History Brush, Art
  History Brush, Smudge, Blur, Sharpen, Dodge, Burn, Sponge and Mixer Brush,
  with a Simulate Pressure checkbox. The stroke drives the chosen tool along
  each subpath with that tool's current options. Simulate Pressure tapers the
  pressure from 0 at both ends to 1 at the middle; Adobe's curve is not
  published, so the taper is approximate.
- **Entry points.** The menu rows and an Alt-click on the Fill or Stroke
  button open the dialogs. A plain click acts at once with the last-used
  settings. Each operation is one "Fill Path", "Fill Subpath", "Stroke Path"
  or "Stroke Subpath" history state.
- **History fill source.** Edit > Fill and Fill Path enable History, which
  fills from the History Brush's source state.

Owner decisions (2026-12-07): wire every tool that can be driven along a path;
enable the History source in Edit > Fill too; take the selected subpaths from
the path selection tools.

## Capabilities

- MODIFIED `ui/paths-panel-menu`: Fill Subpath… and Stroke Subpath… are
  enabled when subpaths are selected, and the rows open dialogs.
- ADDED `tools/fill-path`: the Fill Path dialog and fill.
- ADDED `tools/stroke-path`: the Stroke Path dialog and tool-driven stroke.
- ADDED `tools/fill-history-source`: History as a fill source.

## Impact

`crates/pictura-app/src/cxxqt_object/path_list{.rs,/imp.rs,/fill_stroke.rs}`,
`crates/pictura-app/src/cxxqt_object/document_session/session.rs`,
`crates/pictura-app/src/cxxqt_object/paint_tools/fills{.rs,/imp.rs}`,
`crates/pictura-app/cpp/fill_dialog.{h,cpp}`, `cpp/menu_edit.cpp`,
`cpp/panels/paths_panel{.h,.cpp,_menu.cpp}`, a new
`cpp/panels/stroke_path_dialog.{h,cpp}`, a new `cpp/tools_stroke_path.cpp`,
`cpp/tools.h`, `tst_paths_panel_menu`, `PARITY.md` and `ROADMAP.md`.
