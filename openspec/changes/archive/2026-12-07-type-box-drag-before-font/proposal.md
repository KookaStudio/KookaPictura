# Proposal

## Why

Dragging a new paragraph box with a Type tool draws nothing until the selected
font finishes loading. Opening the session lays the placeholder text out before
the drag is handled, and that first layout registers the face with the engine:
Qt resolves the family, reassembles its tables, and hands them over. The same
thread owns the canvas, so the drag rectangle cannot paint until the font load
returns (#1548).

## What Changes

- Opening a new type session and dragging its box SHALL draw the placement point
  and dashed box from the session frame without laying the text out.
- The text preview, caret, baselines, selection, and overflow SHALL refresh when
  the drag is released (or immediately for a reopened layer or path type), so a
  missing or still-loading font never holds up the box.
- Add a Qt Test that makes a face look unloaded and asserts the box follows the
  drag while no font load happens, then that the load happens on release.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/paragraph-type`: the dragged-box requirement gains the immediate frame
  before the font is ready.

## Impact

- Changes `crates/pictura-app/cpp/tool_type.cpp`, the test hooks in
  `crates/pictura-app/cpp/type_fonts.{h,cpp}`, and the Qt Test
  `tst_paragraph_type`.
- Moves the preview ink-box helper to `crates/pictura-app/cpp/type_ink.h` to keep
  `tool_type.cpp` under its file-size cap (pure move).
- No engine, document-format, bridge, or dependency changes.
