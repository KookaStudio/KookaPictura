# codec/dng-raw-reader Specification

## Purpose
The in-house DNG reader: a DNG's container and tags, and its full-resolution CFA sensor plane normalized by its levels over the active area, as the first stage of opening camera raw files (#86).

## Requirements

### Requirement: A DNG's CFA sensor plane is read from its container

`read_dng` SHALL parse a classic TIFF or BigTIFF container in either byte
order, SHALL require the `DNGVersion` tag, and SHALL read the full-resolution
image (`NewSubFileType` 0, photometric interpretation 32803) from IFD0 or one
of its SubIFDs. Strip and tile layouts SHALL both be read. Compression 1 SHALL
be read at 8 to 16 bits per sample, bit-packed most significant bit first
below 16 bits with each row starting on a byte boundary, and 16-bit samples
in the file's byte order. Compression 7 SHALL be read as ITU T.81 lossless
JPEG with predictors 1 to 7, any component count, restart intervals and point
transform, the decoded samples filling the strip or tile in row order.

#### Scenario: An uncompressed 16-bit strip [dng_uncompressed]

- **WHEN** a little-endian DNG holds a 16-bit uncompressed CFA strip with black 0 and white 65535
- **THEN** the decoded plane equals the written samples and the CFA pattern is reported

#### Scenario: Bit-packed samples [dng_packed]

- **WHEN** the same plane is written uncompressed at 10, 12 and 14 bits per sample with odd row widths
- **THEN** every depth decodes to the written values scaled by its white level

#### Scenario: Lossless JPEG tiles [dng_ljpeg]

- **WHEN** the plane is written as lossless JPEG tiles, once per predictor 1 to 7, with one component and with two components of half the tile width, and once with a restart interval
- **THEN** each decodes to the same plane as the uncompressed file

#### Scenario: Byte order and BigTIFF [dng_container]

- **WHEN** the plane is written little-endian, big-endian, and as little-endian BigTIFF, with the raw image in a SubIFD behind a thumbnail IFD0
- **THEN** all three decode to the same plane

### Requirement: Sensor samples are normalized to the active area

Each sample SHALL pass through the `LinearizationTable` when present, then be
mapped to `round((value − black) · 65535 / (white − black))` clamped to
0–65535, where black is the `BlackLevel` entry for the photosite's position
in the `BlackLevelRepeatDim` pattern plus `BlackLevelDeltaV` for its row and
`BlackLevelDeltaH` for its column. The plane SHALL be cropped to `ActiveArea`,
and positions, the black pattern and the CFA pattern SHALL be measured from
the active area's top-left corner. `DefaultCropOrigin` and `DefaultCropSize`
SHALL be reported relative to the active area.

#### Scenario: Black pattern, deltas and white [dng_levels]

- **WHEN** a DNG has a 2×2 `BlackLevelRepeatDim` with four rational black levels, per-row and per-column deltas, and white 4095
- **THEN** each decoded sample equals the formula above computed independently in the test

#### Scenario: Linearization table [dng_linearization]

- **WHEN** an 8-bit DNG carries a 256-entry `LinearizationTable` into a 14-bit white level
- **THEN** each sample is the table entry normalized by black and white

#### Scenario: Active area and default crop [dng_active_area]

- **WHEN** a DNG's `ActiveArea` starts at an odd row and column inside masked border pixels
- **THEN** the plane has the active area's size, holds the active samples only, and reports the CFA pattern and default crop relative to it

### Requirement: Colour and orientation tags are reported

The result SHALL carry `ColorMatrix1/2`, `ForwardMatrix1/2`,
`CameraCalibration1/2`, `CalibrationIlluminant1/2`, `AsShotNeutral`,
`AnalogBalance`, `BaselineExposure`, `Orientation`, `Make` and
`UniqueCameraModel` as stored, absent tags reported as absent (or the DNG
default where the specification gives one).

#### Scenario: Colour tags round-trip [dng_color_tags]

- **WHEN** a DNG carries both colour matrices, a forward matrix, as-shot neutral, illuminants 17 and 21, orientation 6 and a camera model
- **THEN** each value is reported as written, and the missing calibration matrices are absent

### Requirement: Unsupported or hostile DNGs fail with a typed error

A DNG whose image uses an unsupported compression (anything but 1, 7, 8,
32773, and 34892 for a linear image), photometric interpretation 34892 in
`read_dng`, signed-integer samples, a CFA with fewer than three or more than
four colour planes, a CFA other than red, green and blue without a
`ColorMatrix`, or a non-rectangular `CFALayout` SHALL fail with
`PsdError::Unsupported`. A TIFF without `DNGVersion` SHALL fail with
`PsdError::Invalid`. Declared dimensions SHALL be checked against
`ImageBudget` before any plane is allocated. Offsets, counts, lossless JPEG
frames, inflated and PackBits output, and lossy JPEG frame sizes SHALL be
bounded by the file and the tile, so a truncated or hostile file fails with
an error rather than panicking or allocating its declared size. Deflate,
PackBits and uncompressed chunks SHALL be decoded one row at a time, so a
declared tile wider or taller than its data costs at most one row of memory
before the data runs out, and a lossy JPEG frame's decoded bytes SHALL be
checked against `ImageBudget::max_alloc_bytes` before it is decoded.

#### Scenario: Deferred features are refused [dng_unsupported]

- **WHEN** a DNG uses compression 5, a lossy-JPEG CFA, a linear-raw image read by `read_dng`, signed samples, a two-colour pattern, or a CMYG pattern without a colour matrix, or a TIFF has no `DNGVersion`
- **THEN** each read fails with the matching typed error

#### Scenario: Hostile headers [dng_hostile]

- **WHEN** a DNG declares 200000 × 200000 photosites, a strip offset past the end of the file, a truncated lossless JPEG tile, or a JPEG frame larger than its tile, and when every prefix of a valid DNG is read
- **THEN** each read returns an error and none panics

#### Scenario: Hostile compressed chunks [dng_hostile_codecs]

- **WHEN** a deflate tile inflates to fewer bytes than its tile, a PackBits strip runs short, a deflate stream is truncated, and a lossy JPEG tile declares a frame larger than its tile, and every prefix of a valid deflate DNG is read
- **THEN** each read returns an error and none panics

#### Scenario: Oversized tiles fail on their data [dng_chunk_rows]

- **WHEN** a 2 × 30000 DNG declares one 30000 × 30000 tile holding 100 deflated, or PackBits-packed, zero bytes
- **THEN** the read fails with `PsdError::Truncated` at the first row the data cannot fill

#### Scenario: A lossy frame is charged to the budget [dng_lossy_frame_budget]

- **WHEN** a 16 × 8 lossy linear DNG in one 256 × 256 tile is read with the default budget and with `max_alloc_bytes` 100000
- **THEN** the first read succeeds and the second fails with `PsdError::Invalid` naming the budget, the 196608-byte frame exceeding it

### Requirement: Camera-authored DNGs decode

A camera-authored DNG SHALL decode when the user supplies it; the check is
opt-in because such files are not committable.

#### Scenario: Leica M9 samples [dng_m9_corpus]

- **WHEN** `PICTURA_DNG_CORPUS` names a directory holding the Leica M9 `L1.dng` and `L2.dng`
- **THEN** each decodes to 5216 × 3472 with pattern RGGB, a 2,2 default crop of 5212 × 3468, illuminants 17 and 21, and spot samples equal to values from an independent Python parse of the file

### Requirement: A linear DNG is read as camera RGB

`read_linear_dng` SHALL read a DNG whose full-resolution image is
`LinearRaw` (photometric 34892) with three samples per pixel, in strips or
tiles. The accepted encodings are uncompressed (8–16 bit), lossless JPEG
(2–16 bit), deflate or PackBits as "Deflate and PackBits chunks decode"
requires, floating-point samples as "Floating-point samples are normalized
and clipped at white" requires, and lossy JPEG as "Lossy JPEG linear DNGs
decode" requires. Each integer sample SHALL pass through the
`LinearizationTable` when present and be normalized by its own black and
white level (`BlackLevel` and `WhiteLevel` with one value or one per sample)
to 0–65535, cropped to the `ActiveArea`. It SHALL report the same colour,
crop, orientation, make and model tags as `read_dng`. A linear image with
other than three samples, black-level deltas, or a `BlackLevelRepeatDim`
other than 1 × 1 SHALL fail with `PsdError::Unsupported`. A CFA image SHALL
fail with `PsdError::Unsupported`. `read_dng` SHALL keep refusing a linear
image.

#### Scenario: Uncompressed linear DNG with levels [dng_linear_read]

- **WHEN** a 12 × 8 uncompressed 16-bit linear DNG with black levels (100, 200, 300), white level 4095 and an active area of rows 1–7, columns 2–12 is read
- **THEN** the camera RGB is 10 × 6 and each sample equals `(v − black) × 65535 / (4095 − black)` rounded and clamped

#### Scenario: Lossless JPEG linear tiles [dng_linear_read_ljpeg]

- **WHEN** a 20 × 10 linear DNG of 16 × 16 three-component lossless-JPEG tiles is read
- **THEN** the camera RGB equals the encoded samples

#### Scenario: Unsupported linear forms [dng_linear_refuses]

- **WHEN** a linear DNG with four samples per pixel, one with `BlackLevelDeltaV`, and a CFA DNG are read with `read_linear_dng`, and the 12 × 8 linear DNG with `read_dng`
- **THEN** each read fails with `Unsupported`

### Requirement: Deflate and PackBits chunks decode

Both readers SHALL read compression 8 (zlib deflate) and 32773 (PackBits)
strips and tiles of 8–16-bit integer samples. The decompressed bytes SHALL
be laid out as compression 1 lays them out. The TIFF `Predictor` SHALL be
undone after decompression: 1 is none; 2, 34892 and 34893 add each sample to
the sample `spp`, `2·spp` or `4·spp` positions earlier in its row, wrapping
at the bit depth. Predictors other than 1 SHALL need 8 or 16 bits per
sample. Any other predictor SHALL fail with `PsdError::Unsupported`. A
`Predictor` tag on compression 7 or 34892 SHALL be ignored, as the readers
before #1796 ignored it.

#### Scenario: A stray predictor on lossless JPEG [dng_jpeg_predictor_ignored]

- **WHEN** a lossless JPEG CFA DNG carries `Predictor` 2
- **THEN** it reads the same samples as without the tag

#### Scenario: Deflate tiles with each integer predictor [dng_deflate]

- **WHEN** a 16-bit noise CFA plane is written as deflate tiles with predictors 1, 2, 34892 and 34893, and as deflate strips with predictor 2 at 8 bits
- **THEN** each decodes to the same plane as the uncompressed file

#### Scenario: PackBits strips [dng_packbits]

- **WHEN** the plane is written as PackBits strips at 16 bits, big- and little-endian, and at 12 bits bit-packed
- **THEN** each decodes to the same plane as the uncompressed file

#### Scenario: Linear deflate and PackBits [dng_linear_deflate]

- **WHEN** a three-sample linear DNG is written as deflate tiles with predictor 2 and as PackBits strips
- **THEN** `read_linear_dng` returns the same camera RGB as the uncompressed file

### Requirement: Floating-point samples are normalized and clipped at white

Both readers SHALL read `SampleFormat` 3 at 16 bits (IEEE half), 24 bits
(sign, 7-bit exponent biased 63, 16-bit mantissa) and 32 bits (IEEE single).
Samples SHALL be read uncompressed in the file's byte order, or deflate- or
PackBits-compressed with predictor 1 or with the floating-point predictors
3, 34894 and 34895. A floating-point predictor undoes a byte-wise
difference of stride `spp`, `2·spp` or `4·spp` over each row, then
regroups the row's byte planes (most significant first) into big-endian
words. `WhiteLevel` SHALL default to 1.0. Each sample SHALL be mapped to
`round((value − black) · 65535 / (white − black))` clamped to 0–65535, so
values above white clip. The `LinearizationTable` SHALL NOT apply to float
samples. A float plane SHALL be charged at four bytes per sample against
`ImageBudget`. Not-a-number samples SHALL read as 0.

#### Scenario: Float depths and predictors [dng_float]

- **WHEN** a ramp CFA plane of values 0–1 is written as 32-bit floats uncompressed (both byte orders) and deflated with predictors 3 and 34894, as 16-bit and 24-bit floats deflated with predictor 34895, and as a linear DNG of 32-bit floats deflated with predictor 3
- **THEN** each 32-bit sample decodes to `round(v · 65535)`, and each 16- and 24-bit sample to `round(v' · 65535)` where `v'` is `v` rounded to that format by the test's own converter

#### Scenario: Above-white values clip [dng_float_clip]

- **WHEN** a float plane holds −0.5, 0.25, 1.0, 3.0 and NaN with no `WhiteLevel`, and again with `WhiteLevel` 4 and `BlackLevel` 1
- **THEN** the first reads 0, 16384, 65535, 65535 and 0, and the second reads 0, 0, 0, 43690 and 0

### Requirement: Lossy JPEG linear DNGs decode

`read_linear_dng` SHALL read compression 34892 with 8-bit samples: each
strip or tile is a complete baseline JPEG stream, decoded to three
components (YCbCr converted to RGB). The frame's declared size SHALL be
checked against the chunk before it is decoded, and frames smaller than the
pixels they must cover SHALL fail with `PsdError::Invalid`. Decoded samples
SHALL then pass through the `LinearizationTable` and the levels as integer
samples do. `read_dng` SHALL refuse compression 34892 as `Unsupported`.

#### Scenario: Lossy tiles [dng_lossy_jpeg]

- **WHEN** a 300 × 200 smooth linear image is written as 256 × 256 baseline JPEG tiles at quality 95 with a 256-entry `LinearizationTable`
- **THEN** `read_linear_dng` returns 300 × 200 camera RGB whose mean absolute difference from the table-mapped source is below 1 % of full scale

### Requirement: Non-RGB CFAs are reduced to three camera channels

`read_dng` SHALL read a CFA whose `CFAPlaneColor` lists three or four
distinct colours (codes 0–6) other than exactly red, green and blue, when it
has at least one `ColorMatrix` of N × 3 entries. The colour tags SHALL be
read at their N-colour counts. With `A_k = AnalogBalance · CameraCalibration_k · ColorMatrix_k`,
the reference `A` (the matrix whose illuminant temperature is nearest
6500 K), its pseudo-inverse `P = (AᵀA)⁻¹Aᵀ`, and
`R = diag(1 / sᵣ) · P` with `sᵣ = Σⱼ P_rj` (so a clipped sensor, all ones,
reaches white in every channel; a row whose sum is not positive uses the sum
of its positive weights), the image SHALL report
`ColorMatrix_k = R · A_k`, `AsShotNeutral = R · n` (absent when any entry is
not positive), and no `CameraCalibration`, `AnalogBalance` or
`ForwardMatrix`. `CfaPattern.reduction` SHALL hold `R`'s N columns, and
`colors` SHALL index the N planes in `CFAPlaneColor` order. The reduction is
approximate.

#### Scenario: CMYG reduction [dng_cfa_cmyg]

- **WHEN** a 2 × 2 CMYG DNG (planes 3, 4, 5, 1) with a 4 × 3 `ColorMatrix1` under illuminant 21 and a four-entry `AsShotNeutral` is read
- **THEN** `cfa.colors` is the pattern's plane indices, `reduction` has four columns equal to `R` computed independently in the test, whose weights on each channel sum to 1, the reported `ColorMatrix1` equals `R · CM` (diagonal within 1e-9), and `ForwardMatrix` is absent

#### Scenario: Permuted RGB planes keep the direct path [dng_cfa_rgb_order]

- **WHEN** a DNG lists `CFAPlaneColor` 2, 1, 0 with pattern 0, 1, 1, 2
- **THEN** `cfa.colors` is 2, 1, 1, 0 and `reduction` is absent

### Requirement: OpcodeList2 map opcodes are applied

Both readers SHALL apply `MapTable` (id 7) and `MapPolynomial` (id 8)
opcodes, in list order, in whichever opcode list holds them. In
`OpcodeList2` they apply to the normalized 16-bit active-area plane, whose
origin is the opcodes' origin. Each reaches the samples of planes `Plane` to
`Plane + Planes − 1` in rows `Top` to `Bottom − 1` stepped by `RowPitch` and
columns `Left` to `Right − 1` stepped by `ColPitch`, within the list's
current bounds. `MapPolynomial` SHALL map `x = v / 65535` to `Σ cᵢ xⁱ`
clipped to 0–1. `MapTable` SHALL map `v` to its table entry, the last entry
past the table's end. A truncated list, a zero pitch, a degree above 8, an
empty table, or more than 64 map opcodes in one list SHALL fail with
`PsdError::Invalid` or `PsdError::Truncated`.

#### Scenario: Map polynomials after the levels [dng_opcode_maps]

- **WHEN** a 4 × 2 16-bit linear DNG carries `MapPolynomial` x² on red and 0.6 + 0.5x on blue, and a 16 × 12 CFA DNG carries x² on plane 0
- **THEN** each mapped sample equals the polynomial of its levelled value, rounded, blue clipped at 65535, and green unmapped

### Requirement: Real deflate, float and lossy DNGs decode when supplied

DNGs written by other tools SHALL decode when the user supplies them. The
check is opt-in because such files are not committed.

#### Scenario: Downloaded samples [dng_codec_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory holding the raw.pixls.us Canon EOS 5D Mark III float (deflate predictor 34894, and uncompressed) and lossy DNG samples listed in the test
- **THEN** each decodes with the size and spot samples recorded from an independent parse (for the lossy samples, Pillow's tile decode through their `MapPolynomial` opcodes, which LibRaw matches within one code), or the test skips the file when it is absent

### Requirement: Opcode lists 1 to 3 are applied at their stages

Both readers SHALL apply `OpcodeList1` (tag 51008) to the decoded stored
values over the whole image, before linearization, black and white. They
SHALL apply `OpcodeList2` (tag 51009) to the normalized active-area plane.
They SHALL apply `OpcodeList3` (tag 51022) to the camera RGB: `demosaic`
applies a mosaic DNG's list after it interpolates, and `read_linear_dng`
applies it after `OpcodeList2`. For an integer list 1, a sample's unit value
SHALL be `v / 65535`. For a float list 1 it SHALL be the stored value. A list
holding more than 256 opcodes SHALL fail with `PsdError::Invalid`.

#### Scenario: List 1 runs on the stored values [dng_opcode_list1]

- **WHEN** a 16 × 12 CFA DNG with black 1000 and white 61000, whose stored samples are all 20000, carries an `OpcodeList1` `ScalePerRow` of 2.0 over every row
- **THEN** every sample equals `round((40000 − 1000) / 60000 · 65535)`, not the result of scaling after the levels

#### Scenario: List 3 runs after the demosaic [dng_opcode_list3_mosaic]

- **WHEN** a flat 16 × 12 CFA DNG carries an `OpcodeList3` `ScalePerColumn` of 0.5 on plane 2 over every column
- **THEN** `read_dng`'s samples are unchanged and `demosaic` of it gives every pixel's blue half the blue of the same DNG without the list, red and green equal

#### Scenario: A linear DNG applies list 3 itself [dng_opcode_list3_linear]

- **WHEN** a 4 × 2 linear DNG carries `OpcodeList2` x² on red and `OpcodeList3` `ScalePerRow` 0.5 on red
- **THEN** each red sample equals `round(x² · 0.5 · 65535)` of its levelled value `x`

### Requirement: Per-row, per-column and gain-map opcodes scale the samples

`DeltaPerRow` (10) and `DeltaPerColumn` (11) SHALL add, and `ScalePerRow`
(12) and `ScalePerColumn` (13) SHALL multiply, the unit value of each
reached sample by the `f32` entry of its row `(y − Top) / RowPitch` or
column `(x − Left) / ColPitch`, clipping a 16-bit sample to 0–65535. A
`Count` other than `⌈(Bottom − Top) / RowPitch⌉` (columns:
`⌈(Right − Left) / ColPitch⌉`) SHALL fail with `PsdError::Invalid`. `GainMap`
(9) SHALL multiply each reached sample by the bilinear mix of its four
nearest map points. Map indices are `(rel − Origin) / Spacing`, clamped to
the map. `rel` is the pixel centre relative to the list's bounds, from 0 to 1
on each axis. Plane `p` uses map plane `min(p − Plane, MapPlanes − 1)`. A
gain map with more than 1 000 000 points, zero map planes, or a gain count
that disagrees with its points SHALL fail.

#### Scenario: Deltas and scales per row and column [dng_opcode_delta_scale]

- **WHEN** a flat 4 × 4 linear DNG at 0.5 carries `DeltaPerRow` (0.1, −0.1) with row pitch 2 on red, `ScalePerColumn` (2, 1, 1, 0.5) on green, and a `DeltaPerColumn` whose count is wrong in a second file
- **THEN** red is 0.6 in row 0, 0.4 in row 2 and 0.5 in rows 1 and 3, green is 1.0 (clipped) in column 0 and 0.25 in column 3, and the second file fails with `PsdError::Invalid`

#### Scenario: A gain map lifts the corners [dng_opcode_gain_map]

- **WHEN** a flat 8 × 8 linear DNG at 0.25 carries a 2 × 2 `GainMap` over the whole image with origin 0, spacing 1, gains 1, 2, 2, 4, and one map plane
- **THEN** every plane of each pixel equals `0.25 · g` for the gain `g` that the bilinear mix of the four points gives at its relative centre, within one code

### Requirement: Bad pixels take the mean of their good same-colour neighbours

`FixBadPixelsConstant` (4) SHALL mark every sample equal to `Constant` as
bad. `FixBadPixelsList` (5) SHALL mark its points (`row, col`) and every
pixel of its rectangles. Every bad sample SHALL become the mean of its good
neighbours of the same colour, read before any fix. On a one-plane buffer,
`BayerPhase` gives the colour of `(0, 0)`: 0 red, 1 green on a red row,
2 green on a blue row, 3 blue. A green sample's neighbours SHALL be its
diagonals and the samples two steps away in a straight line. A red or blue
sample's neighbours SHALL be the eight samples two steps away. On a
several-plane buffer, a sample's neighbours SHALL be the eight adjacent
pixels in the same plane. With no good neighbour, the offsets SHALL double,
up to 64 pixels away; past that the sample is kept. A list over 1 000 000
points or 10 000 rectangles, or rectangles whose areas within the bounds
add up to more than four times the bounds, SHALL fail. `ponytail:` the mean of the nearest
same-colour neighbours approximates Adobe's unpublished interpolation.

#### Scenario: Dead pixels by constant [dng_opcode_bad_constant]

- **WHEN** a 16 × 12 RGGB CFA ramp DNG has stored value 0 at a red, a green and a blue site, with `OpcodeList1` `FixBadPixelsConstant` 0 and phase 0
- **THEN** each of those samples equals the mean of its same-colour neighbours' normalized values, within one code, and every other sample is unchanged

#### Scenario: Listed points and rectangles [dng_opcode_bad_list]

- **WHEN** a flat-per-colour 16 × 12 CFA DNG with phase 3 (BGGR) lists one point and a 3 × 3 rectangle set to 65535, in `OpcodeList2`
- **THEN** every listed sample equals its colour's flat value and every other sample is unchanged

### Requirement: Embedded lens corrections are applied

`FixVignetteRadial` (3) SHALL multiply every plane by
`1 + k0 r² + k1 r⁴ + k2 r⁶ + k3 r⁸ + k4 r¹⁰`. `r` is the distance of the
pixel centre from the optical centre, divided by the largest distance from
the centre to a corner of the list's bounds. The centre is
`(left + cx · width, top + cy · height)` of the bounds. `WarpRectilinear` (1)
SHALL resample each plane from `c + m · (f d + t)`, with the radial `f` and
tangential `t` terms of the DNG 1.4 specification. `WarpFisheye` (2) SHALL
resample from `c + m · (rs / r) d`, where `rs` is the odd polynomial in
`atan r`. A warp SHALL carry parameters for one plane or for every plane of
the image, and SHALL fail with `PsdError::Invalid` otherwise. Warps sample
bilinearly, clamped to the bounds, and their output copy is charged to
`max_alloc_bytes`. They are always applied, as in CS6's Camera Raw.
`ponytail:` bilinear sampling approximates Adobe's unpublished kernels.

#### Scenario: Radial vignette [dng_opcode_vignette]

- **WHEN** a flat 9 × 9 linear DNG at 0.25 carries `FixVignetteRadial` k0 = 1, other terms 0, centre 0.5, 0.5
- **THEN** the centre pixel is 0.25, and every pixel equals `0.25 · (1 + r²)` for its own `r`, within one code

#### Scenario: Identity and scaling warps [dng_opcode_warp_rectilinear]

- **WHEN** a 16 × 16 linear ramp DNG carries `WarpRectilinear` with kr0 = 1 and every other term 0, and then a copy with kr0 = 0.5
- **THEN** the first image is unchanged, and the second equals the bilinear sample of the source at `c + 0.5 · (p − c)` for each pixel centre `p`

#### Scenario: A fisheye warp [dng_opcode_warp_fisheye]

- **WHEN** a 16 × 16 linear ramp DNG carries `WarpFisheye` with kr0 = 1 and every other term 0
- **THEN** each pixel equals the bilinear sample of the source at `c + m · (atan r / r) d`, and the centre pixel is unchanged

#### Scenario: Warp parameters must match the planes [dng_opcode_warp_planes]

- **WHEN** a linear DNG carries a `WarpRectilinear` with 2 planes of parameters, or a 64 × 64 linear DNG with a warp is read with `max_document_bytes` 60000
- **THEN** each fails with `PsdError::Invalid`, and the second DNG without its warp reads under the same budget

### Requirement: TrimBounds narrows the bounds and the default crop

`TrimBounds` (6) SHALL intersect the list's current bounds with its
rectangle, without moving or resizing the pixels. Each later opcode's area
SHALL be intersected with the bounds, and warps, vignette and gain maps
SHALL use them. List 2 SHALL start from list 1's bounds, moved to the active
area's origin and intersected with the active area. List 3 SHALL start from
list 2's bounds. The reported `default_crop` SHALL be the default crop
intersected with list 3's final bounds.

#### Scenario: Trims in lists 1 and 3 [dng_opcode_trim]

- **WHEN** a 20 × 16 CFA DNG with active area 2, 2, 14, 18 carries `OpcodeList1` `TrimBounds` 4, 4, 16, 20 and `OpcodeList3` `TrimBounds` 0, 0, 10, 12
- **THEN** `default_crop` is x 2, y 2, width 10, height 8, the samples equal those of the same DNG without opcodes, and `opcodes.list3_trimmed()` is true (false without opcodes)

### Requirement: Opcodes that cannot be applied are reported

An opcode with an id outside 1–13 SHALL be skipped. Without the Optional
flag (bit 0), its name SHALL be listed in the image's `opcodes.skipped`:
`WarpRectilinear2` for id 14, else `opcode N`. Names are de-duplicated and
in list order. With the flag, it SHALL be skipped silently. `RawSource`
SHALL carry the same names as `skipped_opcodes`.

#### Scenario: Unknown opcodes [dng_opcode_skipped]

- **WHEN** a CFA DNG carries an `OpcodeList2` with id 14 (flags 0), id 99 (flags 1), and id 14 again, plus an `OpcodeList3` with id 40 (flags 0)
- **THEN** the image decodes, and `opcodes.skipped` is `WarpRectilinear2`, `opcode 40`, as is `decode_raw_source`'s `skipped_opcodes`

### Requirement: Malformed opcode lists fail cleanly

A truncated list, a parameter count that disagrees with its opcode's
fields, or a limit exceeded SHALL fail with `PsdError::Invalid` or
`PsdError::Truncated`, and SHALL NOT panic.
A malformed opcode with the Optional flag SHALL instead be skipped
silently, as the DNG spec lets a reader skip an Optional opcode.

#### Scenario: Every prefix of every opcode [dng_opcode_hostile]

- **WHEN** a list holding one opcode of each id 1–13 is cut at every byte, and lists over the opcode, point, rectangle and gain-map limits are parsed, and rectangles covering a 4 × 4 image five times are applied
- **THEN** each fails with a typed error and none panics

#### Scenario: A malformed Optional opcode is skipped [dng_opcode_optional_malformed]

- **WHEN** a list holds one `TrimBounds` with three parameter words instead of four, once with the Optional flag and once without
- **THEN** the Optional one parses to an empty list with nothing reported, and the other fails with a typed error

### Requirement: Real DNGs with opcodes decode when supplied

DNGs with opcodes written by cameras SHALL decode with no skipped opcode
when the user supplies them. The check is opt-in because such files are not
committed.

#### Scenario: Downloaded opcode samples [dng_opcode_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory holding the raw.pixls.us samples listed in the test (Google Pixel 4a and 7 Pro, Leica Q and Q2, and DJI FC220 and FC7303 DNGs, which carry all three opcode lists and the gain map, bad-pixel, vignette and rectilinear-warp opcodes)
- **THEN** each develops with no skipped opcode, a file with `OpcodeList3` keeps it for the demosaic, and its develop, scaled to 64 pixels wide and histogram-matched, is no farther in mean absolute luma from the file's embedded camera preview than the develop of a copy whose opcode list tags are renamed (within 0.1), and the samples together come at least 20 % closer; a missing file is skipped
