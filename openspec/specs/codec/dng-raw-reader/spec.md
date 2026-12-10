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

Both readers SHALL apply the raw IFD's `OpcodeList2` `MapTable` (id 7) and
`MapPolynomial` (id 8) opcodes, in list order, to the normalized 16-bit
active-area plane, whose origin is the opcodes' origin. Each reaches the
samples of planes `Plane` to `Plane + Planes − 1` in rows `Top` to
`Bottom − 1` stepped by `RowPitch` and columns `Left` to `Right − 1` stepped
by `ColPitch`. `MapPolynomial` SHALL map `x = v / 65535` to
`Σ cᵢ xⁱ` clipped to 0–1; `MapTable` SHALL map `v` to its table entry, the
last entry past the table's end. Other opcodes SHALL be skipped. A
truncated list, a zero pitch, a degree above 8, an empty table, or more than
64 map opcodes SHALL fail with `PsdError::Invalid` or `PsdError::Truncated`.

#### Scenario: Map polynomials after the levels [dng_opcode_maps]

- **WHEN** a 4 × 2 16-bit linear DNG carries `MapPolynomial` x² on red and 0.6 + 0.5x on blue, and a 16 × 12 CFA DNG carries x² on plane 0
- **THEN** each mapped sample equals the polynomial of its levelled value, rounded, blue clipped at 65535, and green unmapped

### Requirement: Real deflate, float and lossy DNGs decode when supplied

DNGs written by other tools SHALL decode when the user supplies them. The
check is opt-in because such files are not committed.

#### Scenario: Downloaded samples [dng_codec_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory holding the raw.pixls.us Canon EOS 5D Mark III float (deflate predictor 34894, and uncompressed) and lossy DNG samples listed in the test
- **THEN** each decodes with the size and spot samples recorded from an independent parse (for the lossy samples, Pillow's tile decode through their `MapPolynomial` opcodes, which LibRaw matches within one code), or the test skips the file when it is absent
