# Proposal

## Why

A panel icon cannot be dragged to the end of a compact icon group (#1732).
Dropping on another icon inserts at that icon's index, and dropping between
groups or below the last group opens a new group, but no reachable target means
"append as this group's last panel". Below a group's last icon the flat-strip
index resolves into the next group, or the boundary rules create a new group.

## What Changes

- The lower half of a compact group's last icon and the container under it
  resolve an in-group append target at the group's tab count.
- The drop indicator draws at the append position, after the group's last icon.
- The gap between groups, above the top group, and below the bottom group still
  create a new group.
- A same-group append lands at the end: the commit adjusts the source index
  before clamping, so the resolved tab count is not decremented twice.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column`: the compact drop grammar gains the end-of-group append
  target and its boundary/centre scenarios.

## Impact

`crates/pictura-app/cpp/panels/panel_column_drag.cpp`,
`panel_column_iconic.cpp`, `panel_column.h`, and
`crates/pictura-app/cpp/tests/tst_panels_parity.cpp`. No new dependencies.
