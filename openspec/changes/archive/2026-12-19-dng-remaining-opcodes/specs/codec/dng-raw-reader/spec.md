## MODIFIED Requirements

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

## ADDED Requirements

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
- **THEN** `default_crop` is x 2, y 2, width 10, height 8, and the samples equal those of the same DNG without opcodes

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

#### Scenario: Every prefix of every opcode [dng_opcode_hostile]

- **WHEN** a list holding one opcode of each id 1–13 is cut at every byte, and lists over the opcode, point, rectangle and gain-map limits are parsed, and rectangles covering a 4 × 4 image five times are applied
- **THEN** each fails with a typed error and none panics

### Requirement: Real DNGs with opcodes decode when supplied

DNGs with opcodes written by cameras SHALL decode with no skipped opcode
when the user supplies them. The check is opt-in because such files are not
committed.

#### Scenario: Downloaded opcode samples [dng_opcode_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory holding the raw.pixls.us samples listed in the test (Google Pixel 4a and 7 Pro, Leica Q and Q2, and DJI FC220 and FC7303 DNGs, which carry all three opcode lists and the gain map, bad-pixel, vignette and rectilinear-warp opcodes)
- **THEN** each develops with no skipped opcode, a file with `OpcodeList3` keeps it for the demosaic, and its develop, scaled to 64 pixels wide and histogram-matched, is no farther in mean absolute luma from the file's embedded camera preview than the develop of a copy whose opcode list tags are renamed (within 0.1), and the samples together come at least 20 % closer; a missing file is skipped
