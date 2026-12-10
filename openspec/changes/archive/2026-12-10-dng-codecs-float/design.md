# Design: DNG codecs, floats and non-RGB CFAs (#1796)

## Sources

DNG 1.4/1.6 specification (compression 8, 34892, predictors 34892–34895,
float WhiteLevel default, CFAPlaneColor). TIFF 6.0 (PackBits, Predictor 2).
Adobe Photoshop TIFF Technical Note 3 (floating-point predictor 3). No
third-party decoder code is ported. Deflate uses `flate2`, PackBits uses
the PSD reader's `decode_packbits`, and JPEG uses `image` (zune-jpeg). All
three are already dependencies, so nothing new is added.

## Reader

`decode_plane` becomes generic over the plane's sample type. A per-chunk
decoder (`dng/codecs.rs`) writes `(row, col, value)` into the band:

- **1 / 8 / 32773.** Inflate (zlib) or unpack PackBits into the chunk's
  expected byte count (`tile_w · spp · rows · bytes`). Output is capped at
  that size, so a hostile stream cannot allocate more. Then:
  - **integers**: the existing bit unpack, then the inverse horizontal
    difference with stride `spp` (2), `2·spp` (34892) or `4·spp` (34893),
    wrapping at the bit depth. Predictors need 8 or 16 bits.
  - **floats**: with predictor 3/34894/34895, undo the byte difference
    (stride `spp`, `2·spp`, `4·spp`) over each row's bytes. Then regroup
    the byte planes (most significant first) into big-endian words.
    Without a predictor, words are read in the file's byte order. Words of
    16 (IEEE half), 24 (1-7-16, DNG's FP24) or 32 bits become `f32`.
- **7**: lossless JPEG, unchanged.
- **34892** (linear only, 8-bit): each chunk is a full JPEG stream. Its
  header dimensions must cover the chunk before the decode allocates, and
  it decodes to RGB (or grey for one sample).

Integer planes stay `Vec<u16>`. Float planes are `Vec<f32>`, charged at 4
bytes per sample against the budget. `levels::normalize` takes a
per-sample `f64` fetch, so the `LinearizationTable` applies to integers
only.

## Non-RGB CFAs (`dng/cfa_colors.rs`)

The DNG colour planes for `CFAPlaneColor` codes are 0 R, 1 G, 2 B, 3 C,
4 M, 5 Y and 6 W. A pattern whose planes are exactly {R, G, B} keeps the
existing path. Otherwise, with N = 3 or 4 distinct colours:

1. Read `ColorMatrix1/2` (N × 3), `CameraCalibration1/2` (N × N),
   `AnalogBalance` and `AsShotNeutral` (N) at their N-colour counts.
2. `A_k = AB · CC_k · CM_k` (N × 3). The reference `k` is the matrix whose
   illuminant temperature is nearest 6500 K, or whichever matrix exists.
3. `P = (AᵀA)⁻¹ Aᵀ` (3 × N, camera-N → XYZ). Then `D = diag(1 / Σⱼ max(P_rj, 0))`,
   so any input in [0, 1]ᴺ maps to at most 1 in each synthetic channel.
   `R = D · P`.
4. Rewritten tags: `CM'_k = R · A_k` (3 × 3), `AsShotNeutral' = R · n`
   (absent when any entry ≤ 0), with `CameraCalibration`, `AnalogBalance`
   and `ForwardMatrix` absent.
5. `CfaPattern.reduction = Some(R as N columns of [f64; 3])`, and
   `colors` index the N planes.

`demosaic` with a reduction uses N-channel bilinear (the existing
window-widening mean) and projects each pixel through `R`, clamped to
0–65535. AHD and X-Trans need three colours, so they never apply. This is
exact for the reference illuminant's matrix and approximate for the
other. `ponytail:` no per-camera N-colour profile.

## Writer (`dng/write/encode.rs`)

| `DngEncoding` | Compression | Samples | Predictor | Tags |
|---|---|---|---|---|
| `LosslessJpeg` | 7 | u16 | — | white 65535 |
| `Deflate` | 8 | u16 LE | 34892 mosaic / 2 linear | white 65535 |
| `PackBits` | 32773 | u16 LE, each row packed alone | 1 | white 65535 |
| `Float16`, `Float32` | 8 | `v / 65535` as half or single | 34894 mosaic / 3 linear | `SampleFormat` 3, white 1 |
| `LossyJpeg` | 34892 | 8-bit `round(255 · (v/65535)^(1/2.2))` | — | 256-entry `LinearizationTable` `round(65535 · (i/255)^2.2)` |

The tiles stay 256 × 256, with ragged edges padded as now. `LossyJpeg`
uses JPEG quality 90 (`ponytail:` Adobe's quality is unpublished) and is
refused for a mosaic (DNG allows lossy JPEG on `LinearRaw` only). Below
Camera Raw 6.6, every encoding except `LosslessJpeg` fails with
`Invalid`.

## App

`DngOptions` gains `lossy`, and the bridge `raw_save_dng_start` gains a
`lossy` argument. `read_image` writes linear when `lossy`, when the plane is
a SuperCCD grid, or when the CFA has a reduction. Save Options adds
`rawSaveLossy` "Use Lossy Compression". It is enabled only while
Compatibility is Camera Raw 6.6 and later, and unchecked when disabled. New
strings are hand-inserted into `translations/pictura_{de,fi}.ts`.
