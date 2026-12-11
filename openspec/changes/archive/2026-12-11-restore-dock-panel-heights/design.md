# Design

## Context

`PanelColumn` hosts panel groups in a vertical `QSplitter` inside a
`QScrollArea`. The splitter's live sizes are the only place a dragged group
height exists. `PanelColumn::savePanelState` serialized each group's order,
visibility, minimized and collapsed state, and `PanelHost::regroupAndApply`
rebuilt the groups from that JSON, but neither side carried the heights. The
active workspace's layout is a snapshot of the same JSON, so the loss also
survived a workspace switch.

## Goals / Non-Goals

**Goals:**

- A dragged group height survives a restart and a workspace switch.
- Restored heights stay within the available column height, including when the
  window is maximized after the first layout.
- A divider drag does not save the whole session on every mouse move.
- The normal-mode heights survive an iconic-mode flip.

**Non-Goals:**

- Floating panel and column geometry, covered by #451 and #758.
- Persisting per-panel content scroll positions.

## Decisions

### D1. Store the height on each group record

`savePanelState` writes a `height` next to `name`, `order`, `visible`,
`minimized` and `collapsed`. `regroupAndApply` reads it while it rebuilds the
groups. Old layouts without `height` keep the default sizes.

### D2. A pending restore, applied when the splitter has geometry

`PanelGroup` remembers its persisted height and whether a restore is pending.
At startup the splitter has no height, so `applyPendingGroupHeights` waits for
the show/resize pass. The splitter also has an event filter for its own resize,
which covers a rail-to-normal flip where the column itself does not resize.

The pending marker survives until the user drags a divider. Until then a window
resize re-applies the stored heights, so a maximize that lands after the first
small layout still restores the intended positions instead of letting the
equal splitter stretch factors move the dividers.

### D3. A real drag replaces the stored heights

`QSplitter::splitterMoved` also fires for programmatic size changes (showing the
splitter, a window resize). Only a signal while the left mouse button is held is
a user drag; it captures the live sizes and clears the pending restore.
Programmatic signals still schedule a save, which writes the stored heights.

### D4. Coalesce the drag save

`PanelColumn` asks `PanelHost::scheduleSessionSave` to start the existing 400 ms
`sessionSaveTimer_` instead of emitting `stateChanged`, which saves immediately.
A drag therefore writes once, after the mouse settles.

### D5. Capture normal-mode heights before the iconic strip hides the splitter

A hidden splitter keeps a stale height. `setRailMode(true)` captures the live
heights first; the save path prefers the remembered height in rail mode, and the
expand path applies it after the splitter has a real height again.
