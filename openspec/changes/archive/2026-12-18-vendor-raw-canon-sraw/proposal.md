# Proposal

## Why

Canon's reduced-size raws (sRAW1/mRAW and sRAW2/sRAW, EOS 40D to 6D Mark
II-era CR2 bodies) store camera-demosaiced YCbCr as a subsampled lossless
JPEG instead of a Bayer mosaic. `read_raw` refuses them with "subsampled
lossless JPEG", so File > Open cannot open them, even for bodies such as the
7D that have camera colour since #1865 (#1875).

## What Changes

- The lossless JPEG decoder learns Canon's subsampled frames: a first
  component sampled 2 × 1 or 2 × 2, the others 1 × 1, decoded with LibRaw's
  chained luma prediction.
- A new CR2 sRAW reader, ported openly from LibRaw 0.22.1's
  `canon_sraw_load_raw` and the ColorData `sraw_mul` reader (LGPL-2.1, owner
  decision): it places the units by the CR2 slices, interpolates the chroma,
  converts YCbCr to camera RGB with LibRaw's two per-body formulas, scales by
  `sraw_mul`, and applies LibRaw's geometry fixes (swapped frame size, EOS 5DS
  reshape, sensor-ratio crop, EOS 80D size, 3344/3872 widths). The result is
  linear camera RGB, read like a linear DNG.
- `decode_raw_source` routes a CR2 sRAW through that reader without a
  demosaic. Colour, as-shot white balance and refusal of bodies without
  matrices are those of full-size CR2s. The as-shot white balance is applied
  on top as for a full raw, because LibRaw's `sraw_mul` scaling already
  returns the pixels to camera-native RGB (measured: the as-shot render
  matches each sample's embedded JPEG, the unity render is green).
- Save Image writes an sRAW as a linear DNG, since it has no mosaic.
- `read_raw` still refuses an sRAW: it has no CFA plane.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codec/vendor-raw-containers`: adds the CR2 sRAW reader requirement.
- `codec/raw-develop`: adds sRAW routing without a demosaic.
- `document/raw-save-image`: an sRAW saves as a linear DNG.

## Impact

`crates/pictura-codec/src/dng/ljpeg.rs`, new `cr2_sraw.rs`, `develop.rs`,
`vendor.rs`/`mod.rs` exports; the app's `save_dng.rs`. Tests in
`crates/pictura-codec/tests/camera_raw/`. `assets/PROVENANCE.md` (LibRaw port),
`PARITY.md` and `ROADMAP.md` rows for #1875. No new dependencies.
