# Proposal: snap-type-dashed-box

## Why

Issue #1550 reports that when you drag text with the Type tool, only the box
around the used characters (the ink box) snaps. The full dashed type box drawn
round the text does not snap. The issue asks for the dashed box to snap as well,
and for the ink box to keep snapping.

## What Changes

- While the Type tool drags live text, the ink box and the dashed type box
  move together. Each one snaps to the same targets. On each axis the box that
  needs the smaller adjustment wins, and the ink box wins a tie.
- The Type tool's text move also snaps to View > Snap To targets (guides,
  grid, slices, layers, document bounds), as the Move tool does. Before this
  change it used Smart Guides only. A Smart Guide and a Snap To target compete
  per axis, as they do for the Move tool.
- The Move tool and type layers used as reference targets are unchanged. They
  still use the layer's pixel content box (owner decision, #1550).

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/smart-guides`: adds "The Type tool's text move snaps both type boxes".

## Impact

- `crates/pictura-app/cpp/snap.h`, `snap.cpp`: a pure two-box snap that picks
  the nearer box per axis.
- `crates/pictura-app/cpp/tool_type.cpp`: the text move snaps the ink box and
  the dashed box through Smart Guides and Snap To.
- `crates/pictura-app/cpp/tests/tst_view_snap.cpp`,
  `tst_view_snap_tools.cpp`, `tst_smart_guides.cpp`: new tests.
- No new dependencies.
