# Proposal

## Why

OpenEXR files that store luminance and subsampled chroma (`Y`, `RY`, `BY`) are
refused on open (#2067). OpenEXR's own RGBA interface writes them, and two of
the twelve sample files checked for #1507 use them.

## What Changes

- Read `Y`/`RY`/`BY` images with optional `A`, chroma at half resolution in both
  directions or at full resolution, in every supported compression.
- Reconstruct the chroma and convert to RGB with luminance weights from the
  file's primaries, or Rec. 709 when it has none.
- Open them as 32-bit RGB documents in linear light, like other OpenEXR files.
- Keep refusing any other subsampling, with a message that names it.
- Update PARITY P-FMT-21 and the ROADMAP entry.

## Capabilities

### Modified Capabilities

- `interop/openexr-file-io`: luminance/chroma images open as RGB instead of
  being refused.

## Impact

`pictura-codec` (`openexr` reader), `pictura-color` (luminance weights),
fixtures, tests, `PARITY.md` and `ROADMAP.md`. No new dependency.
