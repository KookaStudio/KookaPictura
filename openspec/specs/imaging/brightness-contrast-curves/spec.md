# imaging/brightness-contrast-curves Specification

## Purpose
The Brightness/Contrast transfer curves, normal and legacy, measured against Photoshop CS6 output: the legacy curve exactly, the normal curve as a marked approximation.

## Requirements

### Requirement: Legacy Brightness/Contrast curve

With Use Legacy on, Brightness/Contrast SHALL map each colour channel `v`
(0…255) about a pivot `P` with contrast scaled to `s = trunc(255·c/100)`. For
contrast `0 ≤ c < 100` the brightness `b` SHALL be added before the stretch:
`out = clamp(P + round((v + b − P)·255/(255 − s)), 0, 255)`. For `c < 0`
it SHALL be added after the squeeze:
`out = clamp(P + round((v − P)·(255 + s)/255) + b, 0, 255)`. Rounding
SHALL be half away from zero. Contrast 100 SHALL be a threshold: 255 where
`v + b ≥ P`, otherwise 0. Brightness and contrast SHALL each accept −100…100.

Image > Adjustments SHALL take `P` as the mean Rec. 601 luma
(`0.299·R + 0.587·G + 0.114·B`), rounded half up, of the pixels it adjusts:
the selected pixels of the whole layer, or the whole layer without a
selection, skipping fully transparent pixels. A preview of part of the layer
SHALL use the same pivot as the commit. An adjustment layer SHALL use `P = 127`.
How Photoshop weighs partly selected or partly transparent pixels is
unmeasured; any coverage and any alpha SHALL count the pixel whole.

#### Scenario: Legacy reproduces the measured Photoshop tables [bc_legacy_math]

- **WHEN** `pictura-adjust::legacy_matches_photoshop_points` applies legacy
  settings (16 of the owner's 21 probes, among them −100/−100, 100/100,
  16/100, 0/99 and 40/90) to a grey ramp, whose mean pivots at 128
- **THEN** every listed point equals the value Photoshop wrote for that setting

#### Scenario: The dialog pivots at the mean, a layer at 127 [bc_legacy_pivot]

- **WHEN** `pictura-adjust::legacy_pivot_follows_route` builds legacy 100/66
  with pivot 93 (the photo's mean) and as an adjustment layer, and
  `pictura-adjust::pivot_is_rounded_mean_luma_of_counted_pixels` takes the
  pivot of a ramp, of pure green, of a subset, and of nothing
- **THEN** both tables equal Photoshop's output on the owner's photo, 100/100
  at pivot 93 is all white, and the pivots are 128, 117, 5 and 128

#### Scenario: The pivot covers the whole selected, visible target [bc_pivot_target]

- **WHEN** `pictura-render::legacy_brightness_contrast_pivots_on_the_target_mean`
  applies legacy 0/50 to a layer of 40 and 200 halves: to the right half's
  section, through a selection of the right half, and with the left half
  transparent
- **THEN** the section pivots on the whole layer (120) and turns white, while
  the selection and the transparent case pivot at 200 and keep 200

#### Scenario: Photoshop's renders of a photo [bc_photo_corpus]

- **WHEN** `pictura-adjust::legacy_pivot_matches_photoshop_on_a_photo` applies
  legacy 100/66 to `flower.jpg` beside `PICTURA_BC_CORPUS` through the dialog,
  an adjustment layer and the dialog on a selection (and skips when unset)
- **THEN** the pivots are 93 and 73, and over 90 % of samples equal
  Photoshop's, the rest being JPEG decoder differences

#### Scenario: The dialog previews and applies about the image mean [bcui_dialog_pivot]

- **WHEN** `tst_image_adjustments::brightnessContrastLegacyPivotsOnImageMean`
  sets legacy contrast 50 on a flat 100 grey image, then OK
- **THEN** the preview and the result stay 100, where a 128 pivot gives 72

### Requirement: Normal Brightness/Contrast curve

With Use Legacy off, Brightness/Contrast SHALL apply a brightness curve and then
a contrast curve to each colour channel, on values normalised to 0…1.

For brightness `b > 0`, the curve SHALL be the line `s·x`, `s = 2^(b/110)`, up
to a knee at output `y0 = 0.5 + 0.04·(b/150)²`. From the knee it SHALL follow a
cubic Hermite tail to (1, 1) whose end slope is `1/(1 + 0.084·b)`. Where that
tail would leave 0…1 or decrease, it SHALL use `1 − (1 − y0)(1 − t)^α` instead,
with α keeping the slope continuous at the knee. The curve for `−b` SHALL be the
inverse of the curve for `b`. Contrast `c` SHALL map `y` to
`y − 0.00098·c·sin(2πy)`. Brightness SHALL accept −150…150, and contrast
−50…100. Settings 0/0 SHALL leave the pixels unchanged in either mode.

The curve is a fit to Photoshop output, not Adobe's published algorithm. It
SHALL be marked approximate.

#### Scenario: Normal mode stays close to measured Photoshop points [bc_modern_points]

- **WHEN** `pictura-adjust::modern_matches_photoshop_points` applies normal
  settings to sample levels Photoshop recorded on the probe ramp
- **THEN** each result is within the tolerance listed for its point (1 level on
  flat segments, 3 at +110 and +150)

#### Scenario: Normal brightness is monotone and lowering inverts raising [bc_modern_shape]

- **WHEN** `pictura-adjust::modern_brightness_is_monotone_and_inverse` builds
  the brightness curve for every fifth setting from −150 to 150
- **THEN** each curve is non-decreasing and keeps 0 and 1 fixed, and lowering
  by `b` after raising by `b` returns each level within 1

#### Scenario: The whole Photoshop probe corpus [bc_corpus]

- **WHEN** `pictura-adjust::brightness_contrast_matches_photoshop_corpus` reads
  each `bc_<mode>_<b>_<c>.png` under `PICTURA_BC_CORPUS`, applies the setting to
  `bc-ramp.png`, and compares every pixel (and skips when the variable is unset)
- **THEN** legacy files match exactly, and normal files are within 3 levels,
  where a steep segment is measured along the curve

#### Scenario: Identity and range checks [bc_ranges]

- **WHEN** `pictura-adjust::brightness_contrast_ranges_follow_mode` applies 0/0
  in both modes, legacy 100/−100, and normal 150/−50, and then out-of-range
  values for each mode
- **THEN** 0/0 leaves the pixels unchanged, in-range values apply, and
  out-of-range values are refused

### Requirement: One curve at every depth and on the GPU

Native 16-bit samples SHALL use the same curve as 8-bit, evaluated in floating
point. The GPU compositor SHALL apply Brightness/Contrast through its
lookup-table route, using the table the CPU builds.

#### Scenario: Sixteen-bit follows the 8-bit curve [bc_native_depth]

- **WHEN** `pictura-adjust::brightness_contrast_native_follows_8bit` applies a
  normal and a legacy setting to a 16-bit ramp and to the 8-bit ramp
- **THEN** every 16-bit sample, scaled to 8 bits, is within 1 level of the
  8-bit result

#### Scenario: The GPU uses the CPU table [bc_gpu_lut]

- **WHEN** `pictura-render::brightness_contrast_routes_through_the_lut` asks the
  GPU router about a normal and a legacy Brightness/Contrast layer
- **THEN** both go through the lookup-table route, and the table equals the CPU
  result on a ramp
