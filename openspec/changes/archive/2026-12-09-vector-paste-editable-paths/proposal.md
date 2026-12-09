# Paste PDF artwork as Paths or a Shape Layer

## Why

Edit > Paste As offers Paths and Shape Layer for PDF clipboard artwork but
keeps both disabled, waiting on a captured Illustrator clipboard (AICB)
fixture. Only Illustrator on macOS or Windows can produce that fixture, so the
choices would stay disabled on Linux indefinitely. The `application/pdf`
representation already on the clipboard carries the same outlines as PDF path
operators (#1789).

## What Changes

- Read the painted paths of the clipboard PDF's first page (content stream and
  Form XObjects, with the current transformation matrix) into editable
  subpaths. Clipping-only paths, text and images are not read.
- Enable Paths and Shape Layer when the clipboard PDF has at least one painted
  path.
- Paths replaces the Work Path with the pasted subpaths and makes it active.
- Shape Layer adds one shape layer of every pasted subpath, filled with the
  foreground colour.
- Both destinations scale 1 pt to 1/72 inch at the document's resolution,
  centre the outlines' bounds on the canvas, and record one "Paste" state.
- This path is approximate. CS6 reads Illustrator's private AICB data for these
  destinations, and this change does not read AICB.

## Capabilities

### Modified Capabilities

- `interop/vector-paste-as`: Paths and Shape Layer become available for PDF
  artwork with painted paths.

## Impact

- `pictura-codec`: new `pdf::import::artwork_paths` reader.
- `pictura-app`: new bridge function `paste_pdf_paths`, the Paste As dialog,
  `tst_vector_paste`.
