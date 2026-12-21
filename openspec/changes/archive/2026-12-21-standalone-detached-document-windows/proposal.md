## Why

A detached document window currently looks like a tabbed window with a partial
footer: its header lacks the application icon, its footer only exposes the
document-sizes line with no readout menu, and the readout menu does not offer
the full set of CS6 status readouts. Dragging a tab out should produce a real
standalone document window, and re-docking should restore the tabbed layout.

## What Changes

- A detached document window's header shows the Pictura application icon, the
  document title, and the minimize/maximize/close controls, with no tab strip
  while it holds one document.
- Its footer shows the editable zoom field, a separator, the selected readout,
  and a menu button offering all CS6 document readouts in order, with the
  active readout checked. The default readout is Document Dimensions in pixels
  and PPI.
- The readouts stay in sync with document changes and share the main status
  bar's readout formatting; the main status menu also offers the full list and
  fixes Document Sizes and Document Dimensions to show their proper values.
- Re-docking the detached window returns it to the document tab strip.

## Capabilities

### Modified Capabilities

- `document/document-windows`: standalone detached header, footer readout menu,
  default Document Dimensions, synced readouts, and re-docking.
- `ui/application-shell`: full status-bar readout menu and corrected document
  sizes/dimensions readout text.
