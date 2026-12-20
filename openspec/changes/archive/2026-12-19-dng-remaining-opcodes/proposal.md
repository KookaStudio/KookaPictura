# Proposal: apply the remaining DNG opcodes (#1814)

## Why

#1796 taught both DNG readers `MapTable` and `MapPolynomial` from
`OpcodeList2`, the opcodes lossy DNGs need. Every other opcode is skipped
without a word. `OpcodeList1` (applied to the stored values) and
`OpcodeList3` (applied after demosaic) are not read at all. Phone DNGs carry
their lens shading as `GainMap` opcodes, and compact-camera and drone DNGs
carry distortion and vignetting corrections in `OpcodeList3`. Some DNGs also
mark dead sensor pixels with `FixBadPixelsConstant` or `FixBadPixelsList`.
Today Pictura opens these files with dark corners, uncorrected distortion
and bright or dark specks. Chapter 7 of the DNG 1.4 specification also says
that a reader which cannot apply a non-optional opcode should refuse the
file or warn. Pictura does neither.

## What changes

- **All three lists.** Both readers apply `OpcodeList1` to the decoded
  stored values (integer or float) over the full image, before
  linearization, black and white. `OpcodeList2` is applied, as now, to the
  normalized active-area plane. `OpcodeList3` is applied to the camera RGB:
  for a mosaic DNG at the end of `demosaic`, for a linear DNG right after
  `OpcodeList2`.
- **Every DNG 1.4 opcode.** These are added: `WarpRectilinear` (1),
  `WarpFisheye` (2), `FixVignetteRadial` (3), `FixBadPixelsConstant` (4),
  `FixBadPixelsList` (5), `TrimBounds` (6), `GainMap` (9),
  `DeltaPerRow` (10), `DeltaPerColumn` (11), `ScalePerRow` (12) and
  `ScalePerColumn` (13). Warps sample bilinearly, and bad pixels take the
  mean of their nearest good neighbours of the same colour. Both are marked
  approximate, since Adobe's interpolation kernels are not published.
- **`TrimBounds` narrows the default crop.** The pixels keep their size and
  coordinates. Each list tracks the image bounds, and a trim intersects
  them. The default crop is intersected with the final bounds. Warps,
  vignette and gain maps are relative to the bounds in force when they run.
- **Unapplied opcodes are reported.** An unknown opcode id (for example
  DNG 1.6's `WarpRectilinear2`) without the Optional flag is skipped, and
  its name is listed in `DngImage.opcodes.skipped` (and in the same field of
  `LinearDng` and `RawSource`). An unknown optional opcode is skipped
  silently, as the specification allows.
- **The dialog warns.** The Pictura Raw dialog of a raw open shows a warning
  label naming the skipped opcodes. By owner decision the file still opens.
- **Lens corrections are always on.** CS6's Camera Raw applies a DNG's
  embedded corrections without a switch, and so does Pictura.
- **Save Image keeps `OpcodeList3`.** A mosaic DNG saved from a source with
  `OpcodeList3` writes the source's list unchanged, since the written mosaic
  has not been demosaiced. Below Camera Raw 5.4 (DNG 1.3, the first version
  with opcodes) such a source is saved as demosaiced camera RGB with the list
  applied. Lists 1 and 2 are already applied to the written samples, so they
  are not written.

## Capabilities

- `codec/dng-raw-reader` (modified): opcode lists 1 to 3, the opcode set,
  bounds and trim, and reporting.
- `codec/raw-demosaic` (modified): `OpcodeList3` after the demosaic.
- `codec/dng-writer` (modified): a mosaic write carries `OpcodeList3`.
- `document/raw-save-image` (modified): the linear fallback below DNG 1.3.
- `codec/pictura-raw` (modified): the dialog's opcode warning.

## Out of scope

- Opcodes newer than DNG 1.4, such as `WarpRectilinear2` (id 14). They are
  reported, not applied.
- Adobe's exact interpolation kernels; parity is approximate and no
  reference tool applies these opcodes for a test to compare with.
- A warning for a non-interactive raw open, which shows no dialog.
