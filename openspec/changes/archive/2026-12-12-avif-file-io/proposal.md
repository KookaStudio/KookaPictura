# Proposal

## Why

AVIF images cannot be opened or saved (#1834, tracker #1510). AVIF is a
post-CS6 format, so it is in scope by owner decision. It carries no Photoshop
parity claim.

## What Changes

- Add a Qt-independent AVIF reader: an ISOBMFF/HEIF container parser plus the
  pure-Rust `rav1d` AV1 decoder. It reads 8, 10 and 12-bit still images with
  4:4:4, 4:2:2, 4:2:0 or monochrome chroma, an alpha auxiliary image, grid
  images, rotation and mirror transforms, a clean-aperture crop, ICC or CICP
  colour, and EXIF and XMP metadata.
- Add an AVIF writer: the pure-Rust `rav1e` encoder plus an in-tree container
  writer. It writes 8-bit or 10-bit RGB or monochrome with straight alpha, at a
  quality, speed, near-lossless and chroma choice, and embeds an ICC profile, EXIF
  and XMP.
- Wire AVIF into Open, Open As, Place, the Open dialog filters, Save As, Save a
  Copy and plain Save, with an AVIF Options dialog. 10-bit and 12-bit files open
  as 16-bit documents, and a 16-bit document saves as 10-bit.
- Update PARITY P-FMT-24 and the ROADMAP line. Close #1834 and #1510.

## Capabilities

### New Capabilities

- `interop/avif-file-io`: AVIF decoding, encoding, colour, metadata, safety,
  workflow routing and the options dialog.

### Modified Capabilities

- `interop/image-import`: the engine decodes AVIF natively at the image decode
  edge.

## Impact

`pictura-color` (CICP profiles), `pictura-codec` (new `avif` module, save
catalog and options), `pictura-app` (open, place, save routing, options
dialog, file filters), fixtures, tests, `deny.toml`, `PARITY.md` and
`ROADMAP.md`.

New dependencies, approved by the owner:

- `rav1d` (BSD-2-Clause) decodes AV1. It is used without the `asm` feature, so
  the build needs no `nasm`.
- `rav1e` (BSD-2-Clause) encodes AV1, without the `asm` feature and with
  threading.

`deny.toml` gains one crate-scoped exception, for `to_method` (CC0-1.0, a
dependency of `rav1d`).

`ravif`, `avif-parse` (MPL-2.0) and `avif-serialize` are not used. They lack
4:2:0 output, ICC or XMP embedding, or an allowed licence.
