# Design

## Context

`avif/encode.rs` encodes colour and alpha AV1 stills through rav1e. rav1e 0.8.1
(and current master) clamps `base_q_idx` to at least 1 in `rate.rs` and has no
Walsh–Hadamard transform, so AV1's lossless path (quantizer index 0, `TX_4X4`
WHT) is unreachable. The Lossless option therefore writes identity GBR 4:4:4
(or monochrome) at the finest quantizer, which is near lossless.

## Goals / Non-Goals

**Goals**

- Exact 8-bit and 10-bit lossless AVIF round trips for RGB, RGBA and Gray.
- Keep the codec stack pure Rust and free of C and `nasm`.
- Keep lossy quality, speed, chroma, container and metadata output unchanged.

**Non-Goals**

- Changing the AVIF container, ICC, EXIF/XMP or 10-bit storage depth.
- Replacing rav1e for lossy encoding.
- 12-bit output.

## Decisions

### Encoder split

- Lossy stays on rav1e.
- Lossless uses `gamut-av1` 0.5.0, whose lossless path codes quantizer index 0
  with the forced 4×4 WHT and is verified bit-exact against libaom and dav1d.
  The crate's `decode` feature is disabled.

### Planes and signalling

- The existing identity GBR plane order (Y=G, U=B, V=R) and the monochrome
  plane are passed unchanged to `gamut-color::Planar8`/`Planar16`.
- 8-bit documents use `Planar8`; 16-bit documents use the 10-bit planes the
  writer already derives from native samples.
- The AV1 colour signalling mirrors the existing `nclx` choice: BT.709/sRGB
  with identity (or unspecified for monochrome) when the pixels are sRGB,
  unspecified primaries/transfer otherwise, full range.
- The `av1C` record is built from `gamut_av1::Av1StillConfig` in the same
  four-byte layout rav1e emits (marker/version, profile/level, flags, reserved
  zero). No `configOBUs` are added; the sequence header stays in the item
  payload.

### Alpha

- The alpha auxiliary item is encoded by the same lossless encoder as a
  monochrome (`Cs400`) still at the same depth. It stays a straight-alpha
  auxiliary linked by `auxl`.

### Exactness

- 8-bit samples are coded without quantization, so the reopened 8-bit document
  equals the source exactly.
- 16-bit documents are written at 10 bits from native samples. The lossless
  round trip is exact on that 10-bit grid; the existing decode scaling maps it
  back to 16 bits as `(v * 65535 + 511) / 1023`.

### Naming

- The dialog label and spec text move from Near Lossless to Lossless.
- OpenSpec cannot rename a scenario in place, so the save requirement is
  restated as "AVIF save behavior" with the new `avif-save-lossless` scenario
  tag rather than dropping the old scenario from a modified block.
- The JSON key remains `lossless`; remembered settings and the Rust
  `AvifOptions::lossless` field keep their names.

## Risks / Trade-offs

- A second AV1 encoder is linked. It is used only when Lossless is selected;
  the lossy path and its output are unchanged.
- `gamut-av1` is newer than rav1e. Its lossless path is small and verified
  against both reference decoders; the integration tests also decode every
  lossless file with rav1d and, when available, Pillow.
- Lossless files are much larger than near-lossless ones, as expected.
