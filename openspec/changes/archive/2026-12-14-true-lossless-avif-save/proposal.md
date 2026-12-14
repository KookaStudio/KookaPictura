# Proposal

## Why

The AVIF Save As Lossless option is not lossless (#1838). rav1e 0.8.1, the
pure-Rust AV1 encoder used for AVIF, clamps the quantizer index to at least 1
and has no Walsh–Hadamard transform, so it cannot code AV1's lossless path; the
option currently writes near-lossless data within one step per sample.

## What Changes

- Encode the lossless path with `gamut-av1` 0.5.0, a pure-Rust AV1 still-image
  encoder whose quantizer-index-0 WHT path is verified against libaom and
  dav1d. Lossy AVIF keeps rav1e.
- Rename the option from Near Lossless to Lossless in the dialog, spec and
  tests. The remembered-settings JSON key stays `lossless`.
- Make 8-bit and 10-bit lossless round trips exact: every 8-bit sample equals
  the source, and every 16-bit sample equals the source rounded to the 10-bit
  grid and scaled back to 16 bits.
- Update PARITY P-FMT-24 and the ROADMAP AVIF line.

## Capabilities

### Modified Capabilities

- `interop/avif-file-io`: AVIF save lossless behavior and the options dialog
  label.

## Impact

`pictura-codec` (AVIF encoder, tests), `pictura-app` (AVIF Options dialog and
Qt test), `openspec/specs/interop/avif-file-io`, `PARITY.md` and `ROADMAP.md`.

New dependency: `gamut-av1` 0.5.0 (MIT OR Apache-2.0), with `gamut-color` 3.0
for its planar buffers. It is used only for the lossless path; rav1e remains
the lossy encoder. The crate is `#![forbid(unsafe_code)]`, pure Rust, and
shares its author and core types with the `gamut-webp` dependency already in
`pictura-codec`. No C library or `nasm` is added.
