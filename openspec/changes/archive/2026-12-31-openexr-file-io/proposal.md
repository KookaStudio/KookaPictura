# Proposal

## Why

OpenEXR images cannot be opened or saved (#1507). Photoshop CS6 opens them as
32-bit documents, and Pictura already has 32-bit RGB and Grayscale documents
with no float interchange format other than PSD.

## What Changes

- Add an OpenEXR reader: half, float and uint channels, scanline and tiled
  files, every compression up to DWAB, alpha, chromaticities, and data windows
  that differ from the display window. One RGB(A) or luminance image opens as a
  flat 32-bit document, and the user is told what was left out.
- Add an OpenEXR writer: single-part scanline files from 32-bit RGB and
  Grayscale documents, half or float, with a choice of ten compressions.
- Keep samples exactly as stored and tag the document with a linear profile
  built from the file's chromaticities. Saving linearises a document that is
  not linear.
- Convert 32-bit documents to the display in float, so a linear document does
  not band in the shadows.
- Wire OpenEXR into Open, Open As, Place, Save, Save As and Save a Copy, with
  an OpenEXR Options dialog.
- Update PARITY P-FMT-21 and the ROADMAP line.

## Capabilities

### New Capabilities

- `interop/openexr-file-io`: decoding, encoding, colour, alpha, safety,
  workflow routing and the options dialog.

### Modified Capabilities

- `interop/image-import`: the engine decodes OpenEXR natively at the image
  decode edge.
- `color/hdr-preview-and-color`: profiled 32-bit documents convert to the
  display in float.

## Impact

`pictura-color` (linear profiles and linearisation), `pictura-codec` (new
`openexr` module, save catalog and options), `pictura-app` (open, place, save,
display conversion, options dialog, file filters), fixtures, tests, licence
notices, `PARITY.md` and `ROADMAP.md`.

New dependency: `exr` 1.74 (BSD-3-Clause, pure Rust, `#![forbid(unsafe_code)]`)
without its `rayon` feature. OpenEXR's PIZ, B44, PXR24 and DWA codecs are large
to reimplement, and the alternative is a C++ library.
