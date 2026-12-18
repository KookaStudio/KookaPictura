# Proposal

## Why

Owner review of #1900's PR: with documents in the tab strip and in floating
windows, nothing shows which document has keyboard focus, so `Ctrl+Tab`
cycling is hard to follow. A floating window that holds one document also
repeats its label twice, in the header and in a tab under it.

## What Changes

- The focused document's label (its tab, or its floating window or tile
  header) is bold; every other document label is regular weight and greyed.
  The emphasis follows activation, `Ctrl+Tab` cycling and host moves.
- A floating window shows its tab strip only while it holds two or more
  documents; with one, the header alone names it.

## Capabilities

### New Capabilities

- `document/document-windows`: Focused document emphasis; Single-document
  floating window has no tab strip.

## Impact

`document_float_window.{h,cpp}`, `document_tile_host.{h,cpp}`,
`document_registry{.h,_windows.cpp}`, `theme.cpp`, and
`tst_document_float_chrome`.
