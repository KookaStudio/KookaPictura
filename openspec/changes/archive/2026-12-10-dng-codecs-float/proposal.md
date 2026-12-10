# Proposal: deflate, PackBits and lossy-JPEG DNGs, floating-point samples and non-RGB CFAs (#1796)

## Why

The in-house DNG reader (#396, #1447) reads compression 1 and 7 only and
refuses deflate (8), PackBits (32773) and lossy JPEG (34892), floating-point
samples, and CFAs whose colours are not red, green and blue. These are all
part of DNG 1.4. Adobe DNG Converter writes lossy linear DNGs. HDR merges
(Lightroom, HDRMerge) write deflate-compressed float mosaics. Older
four-colour cameras (CMYG, RGB+Emerald) produce N-colour CFAs. Today
Pictura refuses all of these files. The DNG writer (#402) writes only
lossless-JPEG 16-bit tiles. CS6's Camera Raw Save Options offers **Use Lossy
Compression**, which Pictura lacks.

## What changes

- **Reader codecs.** `read_dng` and `read_linear_dng` read deflate and
  PackBits strips and tiles at 8–16 bits, with the TIFF horizontal
  predictor (2) and DNG's `HorizontalDifferenceX2/X4` (34892/34893).
  `read_linear_dng` reads lossy JPEG (34892) 8-bit tiles. Compression 1 and
  7 are unchanged.
- **Floating-point samples.** Both readers read `SampleFormat` 3 at 16, 24
  and 32 bits: uncompressed (in file byte order), or deflate with the
  floating-point predictors (3, 34894, 34895). Samples are normalized by
  black and white (`WhiteLevel` defaults to 1.0) and clipped to 0–65535.
  `ponytail:` values above white clip; an HDR pipeline is a follow-up.
- **Non-RGB CFAs.** `read_dng` accepts a `CFAPlaneColor` of three or four
  distinct colours other than exactly red, green and blue, provided a
  `ColorMatrix` is present. A 3 × N projection built from the pseudo-inverse
  of the reference `ColorMatrix` maps the N colours to a synthetic
  three-channel camera space. The colour tags are rewritten into that space
  (`ForwardMatrix` dropped, `AnalogBalance` and `CameraCalibration` folded
  in). `CfaPattern` carries the projection, and `demosaic` interpolates the N
  colours bilinearly and projects them. The result is approximate.
- **Writer encodings.** `DngWrite` gains `encoding: DngEncoding`:
  `LosslessJpeg` (the default, unchanged), `Deflate`, `PackBits`,
  `Float16`, `Float32` (deflate with the floating-point predictor), and
  `LossyJpeg` (linear only: 8-bit baseline JPEG tiles behind a 256-entry
  `LinearizationTable`). Every encoding except `LosslessJpeg` needs DNG 1.4,
  so it is refused below Camera Raw 6.6.
- **Save Options: Use Lossy Compression.** CS6's checkbox, off by default
  and enabled only at Camera Raw 6.6 and later. When checked, the save
  writes a linear lossy DNG, whatever Convert to Linear Image says. Only
  Preserve Pixel Count is offered.
- **Save Image of a non-RGB CFA** writes linear camera RGB, the same rule as
  a SuperCCD grid.

## Capabilities

- `codec/dng-raw-reader`: MODIFIED (refusals, linear reader), ADDED
  (deflate/PackBits, float, lossy JPEG, non-RGB CFAs).
- `codec/raw-demosaic`: MODIFIED (invalid patterns), ADDED (N-colour
  projection).
- `codec/dng-writer`: ADDED (encodings).
- `document/raw-save-image`: MODIFIED (Save Options, what a save writes).

## Out of scope (follow-ups)

- An HDR (above-white) float pipeline into a 32-bit document.
- Lossy compression's Limit Size menu entries (pixel-count reductions).
- LZW (5) and JPEG XL (52546) DNGs.
- Writing a non-RGB mosaic.
