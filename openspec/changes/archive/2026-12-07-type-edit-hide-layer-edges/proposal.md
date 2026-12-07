# Proposal

## Why

`View > Show > Layer Edges` outlines the active layer's content bounds. When a
type layer is reopened for editing, the layer is hidden and the canvas previews
the new text, but the used-character bbox keeps describing the text before the
edit. Adding lines grows the text while the bbox stays at its old size (#1551).
CS6 draws no used-character bbox during a type edit session.

## What Changes

- While a type edit session is active on a document, draw no Layer Edges
  outline on that document's canvas.
- Restore the outline when the session ends, at the committed text.
- Refresh the outline on session start and end so the change is immediate, not
  only after the next present.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/view-menu`: the Layer Edges overlay requirement gains the type edit
  session rule and its scenario.

## Impact

- Changes `crates/pictura-app/cpp/frame_view.cpp` and the Qt Test
  `tst_type_tools`.
- No engine, document-format, bridge, or dependency changes.
