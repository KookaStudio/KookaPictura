# Proposal: restore-dock-panel-heights

## Why

Issue #1673 reports that vertically stacked dock panels lose the heights the
user dragged them to when the application is closed and reopened. The panel
groups live in a custom vertical `QSplitter`, but the splitter sizes were never
serialized: only each group's panel order, visibility, minimized and collapsed
state went into the panel/workspace JSON. A restart therefore rebuilt every
group at its default height.

## What Changes

- Persist each docked group's splitter height in the active workspace layout.
- Restore the stored heights after the layout is rebuilt, within the available
  column height.
- Coalesce the save triggered by a divider drag instead of saving on every mouse
  move.
- Keep the normal-mode heights across an iconic-mode flip and a restart.
- Add restart, maximized-restart, iconic-restart and drag-save regression tests.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column`: adds "Docked group heights survive a session restore".

## Impact

- `crates/pictura-app/cpp/panels/panel_column.cpp`, `panel_column.h`,
  `panel_column_iconic.cpp`, `panel_column_drag.cpp`: height persistence,
  restore, drag coalescing and splitter resize handling.
- `crates/pictura-app/cpp/panels/panel_group.h`: the group remembers its
  persisted height.
- `crates/pictura-app/cpp/panel_host_workspaces.cpp`,
  `crates/pictura-app/cpp/panel_host.cpp`, `panel_host.h`: apply stored heights
  after a rebuild and expose the debounced session save.
- `crates/pictura-app/cpp/tests/tst_dock_panel_heights_restart.cpp`: the
  regression tests.
- No new dependencies.
