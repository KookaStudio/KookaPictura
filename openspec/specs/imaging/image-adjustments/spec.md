# image-adjustments Specification

## Purpose
The destructive adjustment contract and the CS6 adjustment kinds, with determinism and an oracle.

## Requirements

### Requirement: Destructive adjustment application contract

The system SHALL provide `pictura_adjust::apply(adjustment: &Adjustment, buf: &mut PixelBuffer) -> Result<(), AdjustError>`. `Adjustment` SHALL contain only destructive operations; generative Solid,
Gradient, and Pattern content SHALL belong to `FillContent` and SHALL NOT be
accepted by this interface. For valid parameters and a supported buffer, every
`Adjustment` variant SHALL return `Ok(())`; unsupported input channel counts
remain errors. It SHALL operate in place on a planar 8-bit buffer whose `channels` is 3 (RGB) or 4 (RGBA), treating channels 1, 2, and 3 as the composite color planes and channel 4, when present, as alpha. It SHALL transform every color sample or return an error; it MUST NOT partially apply an adjustment and then fail.

#### Scenario: Apply to a 3-channel planar buffer

- **WHEN** `apply` receives any `Adjustment` with valid parameters and a 3-channel planar buffer
- **THEN** the R, G, and B planes are rewritten in place and `Ok(())` is returned

#### Scenario: Reject an unsupported channel count

- **WHEN** the buffer has a channel count other than 3 or 4
- **THEN** `apply` returns `AdjustError::Unsupported` and leaves the buffer unchanged

### Requirement: Alpha channel preservation

For 4-channel buffers, `apply` SHALL leave channel 4 bit-identical whenever it
succeeds. Only channels 1 through 3 SHALL be modified. Generative fills SHALL
NOT be representable as an `Adjustment` argument.

#### Scenario: All adjustment variants preserve alpha

- **WHEN** each destructive adjustment variant is passed to `apply` with valid parameters and an RGBA buffer
- **THEN** the call succeeds and the alpha plane equals the input alpha plane bit for bit

### Requirement: Parameter validation and error signaling

`apply` SHALL return `AdjustError` instead of panicking when parameters are out of range or buffers are malformed. It SHALL reject a zero-pixel buffer and a buffer whose `data.len()` does not equal `width * height * channels`. Each parameterized adjustment SHALL validate its documented ranges: Levels gamma greater than zero and input black below input white; Curves at least 2 and at most 14 points with strictly increasing inputs; Brightness/Contrast brightness in `-150..=150` and contrast in `-50..=100`; Exposure gamma greater than zero and exposure/offset finite; Posterize levels in `2..=255`; Threshold level in `1..=255`; Hue/Saturation hue in `-180..=180` and saturation/lightness in `-100..=100`; Black & White weights in `-200..=300` percent; Photo Filter density in `0..=100`; Channel Mixer weights and constant no greater than 200 percent in absolute value; Vibrance and saturation in `-100..=100`; Color Balance values finite and within `-100..=100`; Selective Color corrections in `-100..=100`; Gradient Map at least two stops with strictly increasing locations each at most 4096.

#### Scenario: Out-of-range parameters return an error

- **WHEN** an adjustment is given a value outside its documented range, such as Levels gamma `0.0`, Curves with one point, Brightness/Contrast brightness `200`, Exposure gamma `0.0`, Posterize `1`, Threshold `0`, Hue/Saturation hue `200`, Black & White weight `999`, Photo Filter density `150`, Channel Mixer weight `999`, Vibrance `500`, Color Balance `200`, Selective Color correction `200`, Gradient Map with one stop or a location above 4096
- **THEN** `apply` returns `AdjustError::InvalidParams` or `AdjustError::Unsupported` and does not panic

#### Scenario: Malformed buffers error instead of panicking

- **WHEN** `apply` receives a zero-pixel buffer, a 2-channel buffer, or a buffer whose data length does not match `width * height * channels`
- **THEN** `apply` returns `AdjustError` and does not panic

### Requirement: Deterministic application

`apply` SHALL be deterministic. The same adjustment applied to equal input buffers SHALL produce bit-identical output every run, with no random, time, or thread-order dependence.

#### Scenario: Repeated runs match

- **WHEN** the same adjustment is applied to two clones of one buffer
- **THEN** the two output buffers are equal, including for `Auto(Color)` and `HueSaturation`

### Requirement: Levels adjustment

The system SHALL implement `Adjustment::Levels(LevelsParams { input_black, input_white, gamma, output_black, output_white })`, applying, per composite color channel, `t = clamp((v - input_black) / (input_white - input_black), 0, 1)`, then `t' = t^(1/gamma)`, then `out = output_black + t' * (output_white - output_black)`. Defaults SHALL be input black 0, input white 255, gamma 1.0, output black 0, output white 255; the documented input and output levels span 0 through 253 (scripting-DOM clamp) and gamma spans 0.10 through 9.99. Oracle expectation: differential against ImageMagick `-level B%,W%,gamma +level Ob%,Ow%` within an absolute tolerance of 1/255 per sample.

#### Scenario: Gamma above one lightens midtones

- **WHEN** Levels is applied with input black 0, input white 255, gamma 2.0 to a mid-grey sample
- **THEN** the output is lighter than the input

#### Scenario: Input and output points remap and clamp

- **WHEN** Levels maps input black 5 to output black 20 and input white 243 to output white 235
- **THEN** samples at or below 5 read 20, samples at or above 243 read 235, and every output stays within 20 through 235

#### Scenario: Matches ImageMagick

- **WHEN** Levels with gamma 2.0 is applied to the 8x8 oracle image and ImageMagick applies `-level 0%,100%,2.0 +level 0%,100%`
- **THEN** no sample differs by more than 1

### Requirement: Curves adjustment

The system SHALL implement `Adjustment::Curves(CurvesParams { points, red,
green, blue })` where `points` is the composite curve and `red`, `green`, and
`blue` are optional per-channel curves. The composite `points` curve SHALL have
2 through 14 control points in `(input, output)` order, where inputs strictly
increase; each present per-channel curve SHALL satisfy the same 2-through-14
strictly-increasing contract. Each curve SHALL be a monotone cubic Hermite
interpolation (Fritsch-Carlson tangents) evaluated into a 256-entry LUT. The
kernel SHALL apply each present per-channel curve to its own color plane and
then apply the composite `points` LUT to all three color planes. Two endpoints
`(0, 0)` and `(255, 255)` SHALL be the exact identity, so absent per-channel
curves and an identity composite curve leave the buffer bit-exactly unchanged.
Oracle expectation: no faithful ImageMagick operator exists, so the behavior is
covered by known-value and property tests (identity, control points,
monotonicity, per-channel isolation) rather than a differential test.

#### Scenario: Two-point curve is the identity

- **WHEN** Curves is applied with `points` `[(0, 0), (255, 255)]` and no per-channel curves
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: A control point is honored

- **WHEN** Curves is applied with `points` `[(0, 0), (100, 200), (255, 255)]` to a sample at 100
- **THEN** the output sample is 200

#### Scenario: Output is monotone

- **WHEN** Curves is applied to a 0 to 255 ramp with any valid monotone point set
- **THEN** output samples never decrease as the input increases

#### Scenario: A per-channel curve touches only its channel

- **WHEN** Curves is applied with a `red` curve and an identity composite `points` curve to a buffer whose R, G, and B planes differ
- **THEN** the green and blue planes are bit-exactly unchanged and only the red plane follows the `red` curve

#### Scenario: The composite curve applies after the per-channel curves

- **WHEN** Curves is applied with both a per-channel curve and a non-identity composite `points` curve
- **THEN** each color plane is first mapped through its per-channel curve (when present) and then through the composite curve

### Requirement: Brightness/Contrast adjustment

The system SHALL implement `Adjustment::BrightnessContrast(BrightnessContrastParams { brightness, contrast, use_legacy })`. Brightness SHALL default to 0 and span `-150..=150`; contrast SHALL default to 0 and span `-50..=100`; `use_legacy` SHALL default to false. Legacy mode SHALL apply an additive brightness shift then a linear contrast expansion about mid-grey with hard clipping; modern mode SHALL apply a gamma-shaped brightness change and a monotone S-curve through `(0,0)`, `(0.5,0.5)`, `(1,1)` whose central slope is `1 + contrast/100`. Zero brightness and zero contrast SHALL be an exact identity in both modes. Oracle expectation: ImageMagick `-brightness-contrast` diverges (observed max delta 14), so the behavior is covered by property tests for identity, monotonicity in brightness, and mean shift.

#### Scenario: Neutral parameters are identity

- **WHEN** Brightness/Contrast is applied with brightness 0 and contrast 0, in either mode
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Legacy brightness clips, modern contrast stays soft

- **WHEN** legacy brightness +20 is applied to a sample at 250
- **THEN** the output clips to 255
- **WHEN** modern contrast +50 is applied to a 0 to 255 ramp
- **THEN** the endpoints stay 0 and 255, shadows darken, highlights lighten, and the result is monotone

### Requirement: Exposure adjustment

The system SHALL implement `Adjustment::Exposure(ExposureParams { exposure, offset, gamma })` in linear light. It SHALL decode each 8-bit sample from sRGB to linear, apply `c * 2^exposure`, then `+ offset`, then raise to `gamma`, then re-encode to sRGB. Exposure SHALL default to 0.0 EV and span `-20.0..=20.0`; offset SHALL default to 0.0 and span `-0.5..=0.5`; gamma SHALL default to 1.0 and span 0.01 through 9.99. The identity tuple SHALL return before any math. Oracle expectation: Photoshop applies the transfer in linear light while ImageMagick operators run in encoded space, so no differential test is attempted; property tests cover the identity and the one-EV doubling of linear light.

#### Scenario: Identity exposure is bit-exact

- **WHEN** Exposure is applied with exposure 0.0, offset 0.0, and gamma 1.0
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: One EV doubles linear light

- **WHEN** Exposure +1.0 is applied to a mid-grey sample
- **THEN** the decoded linear value of the output is approximately twice the decoded linear value of the input

### Requirement: Invert adjustment

The system SHALL implement `Adjustment::Invert`, computing `out = 255 - v` independently per composite color channel with no parameters. Applying Invert twice SHALL restore the original buffer. Oracle expectation: differential against ImageMagick `-negate` with tolerance 0.

#### Scenario: Known values and involution

- **WHEN** Invert is applied to `(0, 5, 200)`
- **THEN** the result is `(255, 250, 55)`, and applying Invert again restores `(0, 5, 200)`

#### Scenario: Matches ImageMagick

- **WHEN** Invert is applied to the 8x8 oracle image and ImageMagick applies `-negate`
- **THEN** the results are identical

### Requirement: Posterize adjustment

The system SHALL implement `Adjustment::Posterize(levels: u8)` with `levels` in `2..=255`, default 4. Per composite color channel it SHALL set `q = round(v * (levels - 1) / 255)` and output `q * 255 / (levels - 1)`. Levels 255 SHALL be the 8-bit identity and a no-op. The operation SHALL be idempotent. Oracle expectation: ImageMagick `-posterize` bins on an adjacent level (observed max delta 85), so a property test asserts every output is an allowed quantization level and that levels 255 is the identity.

#### Scenario: Quantizes to the target levels

- **WHEN** Posterize 4 is applied to a sample at 64
- **THEN** the output is 85, one of `{0, 85, 170, 255}`

#### Scenario: 255 levels is the identity

- **WHEN** Posterize 255 is applied to a 0 to 255 ramp
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Re-applying does not change output

- **WHEN** Posterize 4 is applied twice to the same buffer
- **THEN** the second application leaves the result unchanged

### Requirement: Threshold adjustment

The system SHALL implement `Adjustment::Threshold(level: u8)` with `level` in `1..=255`, default 128. It SHALL compute composite luminance `Y = 0.299*R + 0.587*G + 0.114*B` (Rec.601) and write 255 to all three color channels when `Y > level`, otherwise 0, so the output is neutral. Equality SHALL fall to black. Oracle expectation: ImageMagick `-threshold` uses Rec.709 luma and diverges up to 255, so property tests assert the output is a subset of `{0, 255}` and that the split is monotone in the level.

#### Scenario: Binarizes by luma

- **WHEN** Threshold 128 is applied to pure red (luma 76), black, white, and mid-grey
- **THEN** the outputs are black, black, white, and black respectively

#### Scenario: Level zero is rejected

- **WHEN** Threshold 0 is applied
- **THEN** `apply` returns `AdjustError::InvalidParams`

### Requirement: Desaturate adjustment

The system SHALL implement `Adjustment::Desaturate` with no parameters. Per pixel it SHALL compute `(min(R, G, B) + max(R, G, B)) / 2`, rounded, and write that value to all three color channels, which is HSL lightness with saturation zero. It SHALL be equivalent to Hue/Saturation with saturation -100 within 1 LSB. Oracle expectation: differential against ImageMagick `-modulate 100,0,100` with tolerance 1.

#### Scenario: Known value and neutral passthrough

- **WHEN** Desaturate is applied to `(12, 104, 22)` and to `(77, 77, 77)`
- **THEN** the outputs are `(58, 58, 58)` and `(77, 77, 77)` respectively

#### Scenario: Matches ImageMagick

- **WHEN** Desaturate is applied to the 8x8 oracle image and ImageMagick applies `-modulate 100,0,100`
- **THEN** no sample differs by more than 1

### Requirement: Auto adjustments

The system SHALL implement `Adjustment::Auto(AutoKind::Tone | AutoKind::Contrast | AutoKind::Color)`. Tone SHALL stretch each color channel independently between percentile bounds that discard 0.1 percent of the population at each extreme. Contrast SHALL stretch all three channels by one joint pair of bounds that discards 0.5 percent, preserving channel ratios so no cast is introduced. Color SHALL apply the per-channel stretch with 0.5 percent clipping, then scale each channel's midtone gamma so the mean near-neutral midtone converges to the shared mean. Bounds SHALL be derived from the histogram of the population being adjusted. When the adjustment is applied destructively through an active selection, the histogram, percentile bounds, and midtone means SHALL be computed from the selected pixels only (coverage greater than zero), while the result SHALL still be written through that selection. Oracle expectation: Adobe's Auto Color Correction solver is closed, so behavior is covered by property tests (per-channel stretch, joint no-cast, midtone neutralization, selection-only statistics).

#### Scenario: Auto Tone stretches the range

- **WHEN** Auto Tone is applied to a ramp whose values span 60 through 200
- **THEN** the dark end maps near 0 and the light end maps near 255

#### Scenario: Auto Contrast does not introduce a cast

- **WHEN** Auto Contrast is applied to a neutral grey ramp
- **THEN** every output pixel keeps R equal to G equal to B

#### Scenario: Auto Color pulls channels toward neutral

- **WHEN** Auto Color is applied to a ramp with a fixed channel offset
- **THEN** the per-channel sums move closer together than before

#### Scenario: Auto uses the selection histogram [ia_auto_selection]

- **WHEN** a two-ramp image has its left half selected and Auto Tone, Auto Contrast, or Auto Color is applied
- **THEN** the selected ramp is stretched using only the selected pixels' histogram and the unselected ramp is unchanged

### Requirement: Hue/Saturation adjustment

The system SHALL implement `Adjustment::HueSaturation(HueSaturationParams { hue, saturation, lightness })`. Hue SHALL default to 0 and span `-180..=180`; saturation SHALL default to 0 and span `-100..=100`; lightness SHALL default to 0 and span `-100..=100`. It SHALL convert each pixel to HSL, rotate hue by the hue value, scale saturation by `1 + saturation/100`, and convert back at the pixel's HSL lightness; it SHALL then blend each RGB channel toward white by `lightness/100` for positive lightness (`c + l·(1 − c)`) and toward black for negative lightness (`c·(1 + l)`), so lightness never changes a pixel's hue or relative chroma. All-zero parameters SHALL be an exact identity, and saturation -100 with lightness 0 SHALL produce a neutral grey at the pixel's HSL lightness. This change covers the composite (Master) path only; the CPU kernels and the GPU shader SHALL implement the same model. Oracle expectation: ImageMagick `-modulate` uses its own HSL space (observed max delta 45), so property tests cover the identity and increased channel spread under positive saturation. The lightness model approximates Photoshop's closed kernel and is not claimed as parity.

#### Scenario: Neutral parameters are identity

- **WHEN** Hue/Saturation is applied with hue 0, saturation 0, and lightness 0
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Saturation minus 100 is grey

- **WHEN** Hue/Saturation is applied with saturation -100
- **THEN** all three color channels of every pixel are equal to the rounded HSL lightness

#### Scenario: Lightness keeps a near-neutral pixel near neutral

- **WHEN** Hue/Saturation is applied with lightness 66 to the dark, nearly neutral pixel `(10, 5, 8)`
- **THEN** each channel moves the same fraction toward white, giving `(172, 170, 171)`, and lightness ±100 gives pure white or black

### Requirement: Black & White adjustment

The system SHALL implement `Adjustment::BlackWhite(BlackWhiteParams { red, yellow, green, cyan, blue, magenta, tint, tint_color })`. The six weights SHALL be percentages in `-200..=300` with defaults red 40, yellow 60, green 40, cyan 60, blue 20, magenta 80. It SHALL decompose each pixel into a neutral component plus a hue-sector pair and apply the matching weights so the result is a pure grey. When `tint` is set, it SHALL map the grey through the tint colour's hue and saturation; a black tint colour SHALL be rejected. Oracle expectation: no faithful ImageMagick operator exists, so known-value tests cover the neutral passthrough, the red weight, and tinting.

#### Scenario: Neutral grey passes through

- **WHEN** Black & White is applied with the default weights to a neutral grey `(100, 100, 100)`
- **THEN** the output is `(100, 100, 100)`

#### Scenario: Pure red uses the red weight

- **WHEN** the default weights are applied to `(200, 0, 0)`
- **THEN** the output is grey 80

#### Scenario: Tint shifts the grey

- **WHEN** tint is enabled with a sepia tint colour and the result is applied to a neutral grey
- **THEN** the red channel is greater than the blue channel

### Requirement: Photo Filter adjustment

The system SHALL implement `Adjustment::PhotoFilter(PhotoFilterParams { color, density, preserve_luminosity })`. Density SHALL default to 25 and span `0..=100`; `preserve_luminosity` SHALL default to true. Per pixel it SHALL compute `C' = C * (1 - d) + F * d` where `d = density/100` and `F` is the filter colour, then rescale toward the input luminance when `preserve_luminosity` is set. Density 0 SHALL be a no-op. Oracle expectation: no faithful ImageMagick operator exists, so property tests cover warming, luminosity preservation, and the density-zero no-op.

#### Scenario: Density zero is a no-op

- **WHEN** Photo Filter is applied with density 0
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Warming filter preserves luminosity

- **WHEN** a warm filter `(255, 180, 80)` is applied at density 25 with luminosity preservation to neutral greys
- **THEN** red exceeds blue and each output luminance is within 3 of the input

### Requirement: Channel Mixer adjustment

The system SHALL implement `Adjustment::ChannelMixer(ChannelMixerParams)` with
the monochrome flag, the RGB rows `red`/`green`/`blue` over three sources, the
RGB constants `constant`, the CMYK rows `ink` over four sources, and the CMYK
constants `ink_constant`. Every weight and constant SHALL be a percentage no
greater than 200 in absolute value.

In RGB the system SHALL compute, per output channel,
`out = (w[0]*R + w[1]*G + w[2]*B) / 100 + constant/100 * 255`, clamped, with
the identity matrix `[100, 0, 0]`, `[0, 100, 0]`, `[0, 0, 100]` and zero
constants. Monochrome SHALL use the red row as one source mix for all three
outputs.

In CMYK the system SHALL compute, per output channel `c`,
`out_c = clamp(sum_s(w_cs/100 * in_s) - constant_c/100, 0, 1)` on unit ink,
where `0` is no ink and `1` is full ink, with the 4×4 identity and zero
constants. A negative constant therefore adds ink (black) and a positive
constant removes it (white). The system SHALL reject a weight or constant
outside `-200..=200`.

Oracle expectation: ImageMagick `-color-matrix` takes fractions while Photoshop
uses percent weights (observed max delta 252), so property tests cover the exact
identities, a hand-computed RGB blend, and a hand-computed CMYK blend.

#### Scenario: Identity matrix is a no-op

- **WHEN** the identity matrix is applied
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Known blend

- **WHEN** the red row is set to sources `[50, 100, 0]` and the pixel is `(50, 100, 200)`
- **THEN** the red output is 125 and green and blue are unchanged

#### Scenario: CMYK identity is a no-op [ia_cm_cmyk_identity]

- **WHEN** the 4×4 CMYK identity is applied to unit ink samples
- **THEN** every sample is bit-exactly unchanged

#### Scenario: CMYK known blend [ia_cm_cmyk_blend]

- **WHEN** the Cyan row is `[0, 100, 0, 0]` and the input ink is C 0.5, M 0.25, Y 0, K 0
- **THEN** the Cyan output is 0.25 and Magenta, Yellow, and Black are unchanged

#### Scenario: CMYK constant adds or removes ink [ia_cm_cmyk_constant]

- **WHEN** the Cyan constant is -50 and then +50 on an input Cyan of 0.25
- **THEN** the first output is 0.75 and the second clamps to 0

#### Scenario: Out-of-range CMYK weights are rejected [ia_cm_cmyk_invalid]

- **WHEN** a CMYK weight or constant is 201 or -201
- **THEN** the CMYK kernel returns `AdjustError::InvalidParams` and leaves the samples unchanged

### Requirement: Vibrance adjustment

The system SHALL implement `Adjustment::Vibrance(VibranceParams { vibrance, saturation })`. Both values SHALL default to 0 and span `-100..=100`. It SHALL convert each pixel to HSL, apply the saturation scale `S * (1 + saturation/100)`, and add a vibrance delta that falls off as `1 - S` and is damped in the skin-tone hue band, then clamp saturation to `[0, 1]`. A pixel whose input saturation is 0 SHALL remain achromatic: the vibrance delta SHALL be skipped at `S == 0`, and the `1 - S` falloff SHALL be unchanged. Saturation -100 SHALL produce a neutral grey. Oracle expectation: no faithful ImageMagick operator exists, so property tests cover the identity, the diminishing boost, neutral-grey preservation, and saturation -100.

#### Scenario: Neutral parameters are identity

- **WHEN** Vibrance is applied with vibrance 0 and saturation 0
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Saturation minus 100 is grey

- **WHEN** Vibrance is applied with saturation -100
- **THEN** all three color channels of the pixel are equal

#### Scenario: Neutral gray stays neutral [ia_vibrance_neutral]

- **WHEN** Vibrance is applied with vibrance 100 and saturation 0 to a 50% neutral-grey pixel
- **THEN** the output equals the input grey and has no hue

### Requirement: Color Balance adjustment

The system SHALL implement `Adjustment::ColorBalance(ColorBalanceParams { shadows, midtones, highlights, preserve_luminosity })`. Each tonal band SHALL hold three shifts in the order cyan-red, magenta-green, yellow-blue, each defaulting to 0 and spanning `-100..=100`. Per pixel it SHALL compute `Y = 0.299*R + 0.587*G + 0.114*B`, weight the three bands with overlapping parabola windows that peak at `Y = 0`, `Y = 0.5`, and `Y = 1`, add the weighted per-channel shifts, and clamp. `preserve_luminosity` SHALL default to true and rescale the result toward the input luminance. A midtone-only shift SHALL leave black untouched. Oracle expectation: no faithful ImageMagick operator exists, so property tests cover the midtone red shift and luminosity preservation.

The adjustment SHALL run in the document's visible colour mode through `apply_in_mode` (and the native-depth `apply_native_in_mode`), selected from `Document::source_mode` or `Document::mode` by the render layer. The default mode SHALL be RGB, and the RGB path SHALL be byte-identical to the mode-less path.

- **Lab documents:** the system SHALL convert the working RGB to CIELAB D50, add the band-weighted Cyan–Red and Magenta–Green shifts to `a` (`a += cyanRed − magentaGreen`), subtract the Yellow–Blue shift from `b` (`b −= yellowBlue`), and convert back. `L` SHALL be unchanged, so Preserve Luminosity is satisfied by construction.
- **CMYK documents:** the system SHALL convert the working RGB to C/M/Y/K with no black generation (`C = 1 − R`, `M = 1 − G`, `Y = 1 − B`, `K = 0`), lower each named ink by its band-weighted shift scaled to the ink range (`C −= cyanRed / 255`, `M −= magentaGreen / 255`, `Y −= yellowBlue / 255`), hold `K`, and convert back. Preserve Luminosity SHALL apply the RGB Rec.601 renormalization to the result. The no-black model is an approximation: the working raster retains no K plate after an edit, and no profile-mediated CMYK conversion is claimed.
- **Dialog readout:** the Color Balance dialog SHALL show a read-only channel row above the bars for the active tone, using the document mode's channel names: `R/G/B` for RGB, `A/B` for Lab (`A = cyanRed − magentaGreen`, `B = −yellowBlue`), and `C/M/Y` for CMYK (the ink change, so the sign is inverted from the slider). The row SHALL follow the tone selector and the per-bar values.

#### Scenario: Midtone shift moves grey toward red

- **WHEN** a midtones red shift of +100 is applied to mid-grey
- **THEN** the red channel increases and black is unchanged

#### Scenario: Luminosity is preserved

- **WHEN** a midtone shift is applied with `preserve_luminosity` set to true to mid-grey
- **THEN** the output luminance is within 3 of the input

#### Scenario: RGB mode is the byte-identical default

- **WHEN** Color Balance is applied through `apply` or `apply_in_mode` with `ColorBalanceMode::Rgb`
- **THEN** both outputs are bit-identical to each other and to the pre-change kernel

#### Scenario: Lab mode moves the A and B channels

- **WHEN** a midtones Cyan–Red +40 shift is applied to mid-grey in `ColorBalanceMode::Lab`
- **THEN** the output Lab `a` increases, a Magenta–Green +40 shift decreases `a`, a Yellow–Blue +40 shift decreases `b`, and `L` stays within one unit of the input

#### Scenario: CMYK mode lowers the named ink

- **WHEN** a midtones Cyan–Red +100 shift is applied to mid-grey in `ColorBalanceMode::Cmyk`
- **THEN** the output is redder (the red channel exceeds green and blue), a Magenta–Green shift is greener, a Yellow–Blue shift is bluer, and the ink model's K value is unchanged

#### Scenario: The dialog readout follows the mode and tone

- **WHEN** the Color Balance dialog is opened on an RGB, Lab, or CMYK document
- **THEN** the readout row shows `R/G/B`, `A/B`, or `C/M/Y` respectively, updates when a bar moves, and resets to the selected tone's own triple

#### Scenario: Other adjustments ignore the mode

- **WHEN** an adjustment other than Color Balance is applied in `ColorBalanceMode::Lab` or `ColorBalanceMode::Cmyk`
- **THEN** its output is bit-identical to the RGB mode

### Requirement: ImageMagick differential oracle and no-equivalent classification

The system SHALL ship `scripts/adjust_oracle.py`, which applies an ImageMagick operator to a raw 8-bit image, and `crates/pictura-adjust/tests/oracle.rs`, which diffs `apply` against it. The test table SHALL have exactly one row for each destructive adjustment variant plus a no-equivalent row for the generative `GradientFill` and `PatternFill`. `SolidFill` is also refused fill content with no `apply`, so it has no oracle row; its refusal is covered by the alpha/refusal tests. Only Levels, Invert, and Desaturate SHALL be diffed (`-level ... +level ...`, `-negate`, `-modulate 100,0,100`), with tolerances of 1, 0, and 1. The other nineteen adjustments SHALL be classified as having no faithful ImageMagick operator and SHALL use tolerance 0: BlackWhite, PhotoFilter, GradientMap, GradientFill, PatternFill, Vibrance, ColorBalance, Auto, Curves, Exposure, BrightnessContrast, HueSaturation, ChannelMixer, SelectiveColor, ColorLookup, Light, ClarityDehaze, Posterize, and Threshold. The differential tests SHALL skip with a message when `magick` is not on `PATH` and MUST NOT be marked `#[ignore]`.

#### Scenario: Mapping table matches the implemented contract

- **WHEN** the oracle tests run
- **THEN** the mapping table has 22 rows, every no-equivalent row has tolerance 0, and each row carries a non-empty note

#### Scenario: Missing ImageMagick skips cleanly

- **WHEN** `magick` is not on `PATH`
- **THEN** the differential tests print a skip message and the suite still passes

### Requirement: Gradient Map adjustment

The system SHALL implement `Adjustment::GradientMap(GradientMapParams {
stops, reverse })`, where each `GradientStop { location, color }` carries a
Photoshop gradient position in `0..=4096` and an RGB colour, and `reverse`
defaults to false. It SHALL map each pixel's Rec.601 luminance `L` through the
gradient: when `reverse` is set it SHALL sample `1 − L` instead, it SHALL
interpolate linearly between the two stops bracketing the sampled position, it
SHALL clamp sampled positions below the first stop and above the last stop to
the endpoint colours, and it SHALL write the sampled colour to the three colour
channels while leaving alpha untouched. `apply` SHALL reject a stop list with
fewer than two stops, a non-increasing `location`, or any `location` above
4096. Oracle expectation: no faithful ImageMagick operator exists, so property
tests cover the identity of a black-to-white ramp over a neutral grey range, the
reversed mapping, and the endpoint clamp.

#### Scenario: Black to white gradient is the identity on neutral greys

- **WHEN** Gradient Map is applied with stops at location 0 colour `[0, 0, 0]` and location 4096 colour `[255, 255, 255]` to a neutral grey ramp
- **THEN** each grey sample maps to itself within 1 LSB

#### Scenario: Reverse flips the lookup

- **WHEN** the same black-to-white gradient is applied with `reverse` true
- **THEN** an input of black maps near white and an input of white maps near black

#### Scenario: Samples outside the stop range clamp to the endpoints

- **WHEN** a two-stop gradient places its stops at locations 1024 and 3072
- **THEN** samples below location 1024 read the first stop's colour and samples above location 3072 read the last stop's colour

#### Scenario: A three-stop gradient honors the interior stop

- **WHEN** a gradient has a distinct interior stop at location 2048
- **THEN** a pixel whose luminance samples location 2048 reads the interior stop's colour rather than a blend of the outer stops

#### Scenario: Invalid stops are rejected

- **WHEN** Gradient Map is given fewer than two stops, duplicate or decreasing locations, or a location above 4096
- **THEN** `apply` returns `AdjustError::InvalidParams` and does not panic

#### Scenario: Alpha is preserved

- **WHEN** Gradient Map is applied to an RGBA buffer
- **THEN** the alpha plane is bit-identical to the input

### Requirement: Selective Color adjustment

The system SHALL implement `Adjustment::SelectiveColor(SelectiveColorParams {
method, ranges })` where `method` is `SelectiveColorMethod::Relative` or
`SelectiveColorMethod::Absolute` and `ranges` is nine `SelectiveRange` records in
reds, yellows, greens, cyans, blues, magentas, whites, neutrals, and blacks
order, each holding `c`, `m`, `y`, and `k` `i16` corrections in `-100..=100`
(default 0). `apply` SHALL reject any correction outside `-100..=100` with
`AdjustError::InvalidParams`. When all nine ranges are zero the kernel SHALL
return the buffer bit-exactly unchanged. Otherwise, per composite pixel, it
SHALL run libpsd's integer pipeline: convert RGB to an integer CMYK with
`c = (255 - r - k) * 255 / (255 - k)` and `k = min(255 - r, 255 - g, 255 - b)`
(and zero c/m/y when `k == 255`), compute the hue as an integer in `0..=359`
from the max/min channels, and copy the source ink to the destination. For the
six hue families (i = 1..=6 at model indices 0..=5) it SHALL compute the window
`r0 = -105 + i*60`, `r1 = r0 + 30`, `r2 = r1 + 30`, `r3 = r2 + 30`; when
`r0 <= hue < r3` it SHALL set the opacity to `255` inside `[r1, r2)`, to
`(hue - r0) * 255 / 30` below `r1`, and to `(r3 - hue) * 255 / 30` above `r2`,
then add, per ink component, `dst += src * corr * opacity / 25500` for Relative
and `dst += 255 * corr * opacity / 25500` for Absolute. For whites, neutrals, and
blacks (i = 7..=9 at model indices 6..=8) it SHALL select by the source black ink
(`i == 7` when `src_black == 0`, `i == 8` when `0 < src_black < 255`, `i == 9`
when `src_black == 255`) with no hue opacity and add, per ink component,
`dst += src * corr / 100` for Relative and `dst += 255 * corr / 100` for
Absolute. All divisions SHALL truncate toward zero, matching C integer division.
The destination ink SHALL be clamped to `0..=255` and converted back to RGB with
`out = (65535 - (ink * (255 - k) + (k << 8))) >> 8`. Oracle expectation: the
conversion is profile-free and its integer RGB-to-CMYK-to-RGB round-trip can
shift a channel by about 2 LSB, so there is no ImageMagick equivalent and no
Photoshop pixel-parity claim; known-value tests cover the identity, the Relative
and Absolute hue windows, and the tonal ranges.

#### Scenario: Neutral Selective Color is the exact identity

- **WHEN** Selective Color is applied with the relative method and all nine ranges zero to any buffer
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: The Relative hue window scales the existing ink

- **WHEN** Selective Color is applied with the relative method and the reds range `m = 50`, the other ranges zero, to a pixel `(200, 100, 50)`
- **THEN** the output is `(200, 61, 51)`, matching libpsd's `src * corr * opacity / 25500` on the reds/yellows overlap

#### Scenario: The Absolute hue window adds full ink

- **WHEN** Selective Color is applied with the absolute method and the reds range `y = 100`, the other ranges zero, to a pixel `(200, 100, 50)`
- **THEN** the output is `(200, 101, 1)`

#### Scenario: Blacks range lightens pure black

- **WHEN** Selective Color is applied with the relative method and the blacks range `k = -100`, the other ranges zero, to a pixel `(0, 0, 0)`
- **THEN** the output is `(255, 255, 255)`

#### Scenario: Whites range adds cyan to pure white

- **WHEN** Selective Color is applied with the absolute method and the whites range `c = 100`, the other ranges zero, to a pixel `(255, 255, 255)`
- **THEN** the output is `(1, 255, 255)`

#### Scenario: Out-of-range corrections are rejected

- **WHEN** a `SelectiveRange` carries a correction above 100 or below -100
- **THEN** `apply` returns `AdjustError::InvalidParams` and does not panic

### Requirement: Color Lookup adjustment

The system SHALL implement `Adjustment::ColorLookup(ColorLookupParams)` where
`ColorLookupParams` carries a `ColorLookupKind` (3-D LUT, abstract profile, or
device link) and an optional parsed three-dimensional lookup
`Lut3d { size, points }` whose points are RGB triples in the `.CUBE` order (red
index fastest, then green, then blue) and whose `size` is the number of grid
steps per axis. `apply` SHALL sample the lookup trilinearly per pixel: normalize
each channel to `0.0..=1.0`, scale by `size - 1`, take the eight surrounding
nodes, and interpolate with the fractional part, writing the sampled RGB to the
colour channels and leaving alpha untouched. When the lookup is `None` (an
abstract-profile or device-link kind, or an embedded format other than a valid
`.CUBE`), `apply` SHALL leave the buffer bit-exactly unchanged. A `Lut3d` with a
size below 2, a size above 64, a point count that is not `size³`, or any
non-finite component SHALL be rejected as `AdjustError::InvalidParams`. Oracle
expectation: no ImageMagick operator applies an arbitrary `.cube` and
Photoshop's sampling is not independently reproducible here, so there is no
Adobe pixel-parity claim; known-value tests cover the identity, exact node
mapping (fixing the red-fastest point order), a trilinear blend, and the
`None` no-op.

#### Scenario: An identity lookup is the identity

- **WHEN** Color Lookup is applied with a `size`-2 identity lookup to any buffer
- **THEN** every colour channel is within 1 LSB of its input and alpha is bit-identical

#### Scenario: A corner node maps exactly

- **WHEN** a lookup's corner node is a distinct colour and a pixel sits exactly on that node
- **THEN** the output is that node's colour within 1 LSB

#### Scenario: The red-fastest point order is honored

- **WHEN** a `size`-3 lookup colours only the node at red 1, green 0, blue 0 and a pixel maps exactly to it
- **THEN** the output is that node's colour, proving the point order is red-fastest

#### Scenario: A missing lookup is a no-op

- **WHEN** `apply` is called with `ColorLookupParams` whose lookup is `None`
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: An invalid lookup is rejected

- **WHEN** a `Lut3d` has a size below 2 or above 64, a point count that is not `size³`, or a non-finite component
- **THEN** `apply` returns `AdjustError::InvalidParams` and does not panic

#### Scenario: Alpha is preserved

- **WHEN** Color Lookup is applied to an RGBA buffer
- **THEN** the alpha plane is bit-identical to the input

### Requirement: Shadows/Highlights adjustment

The system SHALL use the full input layer luminance to compute independent smooth shadow and highlight weights for an expanded Shadows/Highlights adjustment. Both bands SHALL have Amount 0–100%, Tonal Width 0–100%, and Radius 0–500 px. Increasing width SHALL expand the affected range from the corresponding tonal extreme toward and into the midtones; 50% SHALL split the bands near middle gray and 100% SHALL include midtones without affecting the opposite extreme. It SHALL provide Color Correction or grayscale Brightness and Midtone Contrast, each from −100 to +100, and Black Clip and White Clip at 0–10% in increments of 0.01%. Positive Color Correction SHALL increase chroma in adjusted color areas and negative values SHALL decrease it; positive grayscale Brightness SHALL lighten and negative values SHALL darken. Neutral settings SHALL preserve all samples. Invalid parameters SHALL be rejected before any write. Existing four-byte `shdH` settings SHALL retain their former pointwise behavior. Expanded settings SHALL use a distinct versioned `shd2` block and round-trip with all values preserved. The encoding SHALL represent amounts, widths, radii and signed correction values in whole units and clip percentages in 0.01% increments; the encoder SHALL reject values outside those increments. Unsupported versions and malformed expanded blocks SHALL be rejected without applying or rewriting them as legacy settings.

#### Scenario: Lifting shadows and pulling highlights

- **WHEN** Shadows/Highlights with a positive shadow amount is applied to a buffer containing a recoverable shadow pixel, or with a positive highlight amount to a bright pixel
- **THEN** the shadow pixel lightens or the bright pixel darkens respectively

#### Scenario: Neutral amounts are identity

- **WHEN** Shadows/Highlights is applied with both amounts zero
- **THEN** the buffer is bit-exactly unchanged and alpha is preserved

#### Scenario: Invalid amounts are rejected

- **WHEN** either amount is non-finite or outside `0.0..=100.0`
- **THEN** `apply` returns `AdjustError::InvalidParams` and does not panic

#### Scenario: Factory shadow recovery preserves deep blacks

- **WHEN** the expanded factory settings are applied to 8- or 16-bit input containing black, near-black, and recoverable shadow detail
- **THEN** black stays black, near-black tones stay dark, and nearby shadow detail lightens

#### Scenario: Matching pixels have different surrounds

- **WHEN** equally bright shadow pixels have different local neighborhoods and the shadow amount and radius are positive
- **THEN** the darker neighborhood produces more lift and a radius of zero makes the two corrections equal

#### Scenario: Advanced correction and clipping

- **WHEN** the user increases local or global correction on a suitable image
- **THEN** widths 0%, 50%, and 100% progressively expand the affected tonal range, the highlight amount darkens highlights, positive midtone contrast increases tonal separation, and nonzero clipping extends eligible endpoints without division by zero on a flat image
- **AND** positive and negative Color Correction respectively increase and decrease chroma in adjusted color areas, while positive and negative grayscale Brightness respectively lighten and darken

#### Scenario: Precision and parameter compatibility

- **WHEN** an expanded operator is applied to 8- or 16-bit samples
- **THEN** neutral settings preserve color and alpha, 16-bit adjustment retains precision, and invalid parameters leave the input unchanged
- **AND** non-neutral legacy `shdH` blocks produce their former pointwise output at both depths, representable `shd2` settings retain all fields, and nonrepresentable values, unsupported versions or malformed expanded blocks are rejected

### Requirement: Replace Color adjustment

The system SHALL implement `Adjustment::ReplaceColor(ReplaceColorParams { samples, fuzziness, localized, hue, saturation, lightness })`. `samples` is a list of `(x, y, rgb)` picks; `fuzziness` spans `0.0..=200.0`; `hue` spans `-180.0..=180.0` degrees; `saturation` and `lightness` span `-100.0..=100.0`. For each pixel the system SHALL compute a weight as the maximum over samples of a Chebyshev colour-distance ramp (exact match when fuzziness is 0), optionally attenuated by a Gaussian of the pixel-to-sample distance when `localized` is set (a sample with a negative position has no canvas position and is not attenuated), then blend the pixel toward its shifted result by that weight. The shifted result SHALL rotate the hue in HSL, scale each channel's distance from the HSL lightness by `1 / (1 − s)` for `s = saturation/100 ≥ 0` (bounded) or `1 + s` for `s < 0`, and then blend each channel toward white or black by `lightness/100` as Hue/Saturation does; an achromatic pixel therefore takes no hue or chroma. An empty sample list SHALL be an exact identity, alpha SHALL be preserved, and out-of-range or non-finite parameters SHALL be rejected as `AdjustError::InvalidParams`. The shift approximates Photoshop's closed kernel and is not claimed as parity.

#### Scenario: Zero fuzziness selects exact samples only

- **WHEN** Replace Color with fuzziness 0 and one sample is applied to a buffer
- **THEN** only pixels exactly equal to the sample colour change, and no others

#### Scenario: Fuzziness shifts near colours

- **WHEN** Replace Color with a positive fuzziness and a non-zero hue is applied to pixels near the sample colour
- **THEN** those pixels shift toward the new hue

#### Scenario: Empty samples is identity and alpha is preserved

- **WHEN** Replace Color is applied with an empty sample list, or to an RGBA buffer
- **THEN** the buffer is unchanged, and in the RGBA case the alpha plane is bit-identical

#### Scenario: Raising saturation keeps dark noise near neutral

- **WHEN** Replace Color with saturation 81 is applied to near-black noise pixels of different hues
- **THEN** each stays within 20 levels of neutral, while a dark brown deepens

#### Scenario: A gray cannot be replaced with a colour

- **WHEN** the dialog's Result colour is picked as blue for a black sample
- **THEN** only Lightness moves (hue 0, saturation 0, lightness 50), and the Result swatch and the canvas both show the gray `(128, 128, 128)`

### Requirement: Destructive Color Lookup dialog

`Image ▸ Adjustments ▸ Color Lookup` SHALL open a dialog offering the CS6 preset looks `None`, `Warm Contrast`, `Cool Shadows`, `Faded Film`, `Bleach Bypass`, `Crisp Warm`, and `Moonlight`, defaulting to `None` (the identity). Choosing a preset SHALL rebuild the adjustment's embedded lookup so that `None` leaves the image unchanged and any other preset changes the colour channels while preserving alpha. OK SHALL commit one history state named for the adjustment and Cancel SHALL restore the pre-dialog pixels.

#### Scenario: The dialog opens on the identity look

- **WHEN** the Color Lookup dialog is opened and accepted without changing the preset
- **THEN** the image is unchanged and one adjustment state is recorded

#### Scenario: A non-identity preset changes the image

- **WHEN** `Warm Contrast` is selected and the dialog is accepted
- **THEN** the colour channels change and alpha is preserved

### Requirement: Destructive adjustment dialog enablement

Every destructive `Image ▸ Adjustments` entry backed by an engine kind SHALL be enabled only when the active layer is an editable pixel layer, and choosing it SHALL preview on the canvas without recording history until OK commits exactly one state named for the adjustment; Cancel SHALL restore the pre-dialog pixels bit-identically.

#### Scenario: Cancel restores the pre-dialog pixels

- **WHEN** a destructive adjustment dialog is opened, previewed, and cancelled
- **THEN** the document pixels equal the pre-dialog pixels bit for bit and no history state is recorded

#### Scenario: Refused with no editable layer

- **WHEN** an adjustment dialog is invoked with no document or with a group or adjustment layer active
- **THEN** the command is disabled or refused and the document is unchanged

### Requirement: Photo Filter colour picker samples the image

While the Color Picker opened from the Photo Filter dialog's Color swatch is
open, the canvas SHALL show the eyedropper cursor, and a left click on the
image SHALL set the picker's colour to the document composite at that pixel
as it was before the dialog's preview. The click SHALL reach the canvas even
though both dialogs block input to their parent windows, and it MUST NOT run
the active tool or record history. A click outside the document SHALL leave
the colour unchanged. Closing the picker SHALL end the sampling.

#### Scenario: A canvas click samples the base image

- **WHEN** the Photo Filter preview is on and the user clicks a pixel of the
  image while the Color Picker is open
- **THEN** the picker takes that pixel's un-filtered composite colour, and
  accepting it sets the Color swatch and selects Use: Color

#### Scenario: Closing the picker ends sampling

- **WHEN** the Color Picker closes
- **THEN** the canvas sampler is disarmed and a later click reaches the
  active tool again

### Requirement: Match Color adjustment

The system SHALL implement `Adjustment::MatchColor(MatchColorParams { target, source, neutralize, luminance, color_intensity, fade })` where `target` and `source` are Lab-space statistics (per-channel mean and standard deviation) and the command is reachable from `Image ▸ Adjustments ▸ Match Color…` only for RGB documents with an editable pixel layer active. For each pixel the system SHALL convert to CIELAB and transfer each channel by `(in − target.mean) · (source.std / target.std) + source.mean` (a flat target channel with zero standard deviation SHALL use a scale of 1; zeroed source statistics — no pixel contributed weight — SHALL leave the buffer bit-exactly unchanged), then multiply `L` by `luminance/100` and `a`/`b` by `(color_intensity − 1)/99`. When `neutralize` is set the source mean SHALL be replaced by `[source.mean_L, 0, 0]` so the transfer imposes no colour cast (a gray-world cast removal when the source statistics are the target's own). The result SHALL be blended toward the original pixel by `fade/100`, where fade 0 is the full match and 100 is an exact identity; statistics equal between source and target with default options SHALL be an exact no-op. Statistics SHALL be computed over a whole layer or document composite, each pixel weighted by its straight alpha and, when a selection plane is given, by that selection's coverage. `luminance` and `color_intensity` SHALL span `1..=200` and `fade` `0..=100`; out-of-range or non-finite values SHALL be rejected as `AdjustError::InvalidParams`. Alpha SHALL be preserved, and native-depth apply SHALL refuse the operation (it is dialog-only, with no PSD encoding). The transfer approximates Photoshop's closed kernel and is not claimed as parity.

#### Scenario: Statistics transfer moves the target toward the source

- **WHEN** Match Color is applied to a target with source statistics from a differently coloured image, neutralize off, luminance and colour intensity at 100, and fade 0
- **THEN** the target's per-channel Lab mean moves toward the source's within tolerance

#### Scenario: Neutralize removes the colour cast

- **WHEN** Match Color is applied with neutralize set
- **THEN** the output's mean `a` and `b` are zero (the mean is `[mean_L, 0, 0]`), regardless of the source's cast

#### Scenario: Colour intensity 1 is exactly gray

- **WHEN** Match Color is applied with colour intensity 1
- **THEN** every pixel's three RGB channels are equal within 1 LSB

#### Scenario: Fade extremes

- **WHEN** Match Color is applied with fade 100, or with the source statistics equal to the target's and default options
- **THEN** the buffer is bit-exactly unchanged

#### Scenario: Zeroed source statistics are an identity

- **WHEN** Match Color is applied with zeroed source statistics (an all-transparent source, or "Use Selection In Source" over an empty selection) against a non-flat target
- **THEN** the buffer is bit-exactly unchanged; the target is not collapsed onto the zeroed mean

#### Scenario: Selection-weighted statistics

- **WHEN** statistics are computed over a selection plane
- **THEN** only pixels with non-zero coverage contribute, weighted by their coverage and alpha

#### Scenario: Ignore selection applies to the whole layer

- **WHEN** Match Color is applied with a target selection active and "Ignore Selection When Applying Adjustment" checked
- **THEN** the whole layer is adjusted; with it unchecked, only the selected pixels change

#### Scenario: Invalid parameters are refused

- **WHEN** Match Color is applied with luminance, colour intensity, or fade outside its range or non-finite
- **THEN** the operation fails with `AdjustError::InvalidParams` and the buffer is unchanged, and alpha is never modified

### Requirement: Image > Adjustments dialogs

Each Image > Adjustments dialog entry SHALL open a dialog on the adjustment's
CS6 defaults whose controls preview on the active pixel layer within the
selection; Cancel SHALL restore the layer exactly and record nothing, and OK
SHALL apply the adjustment as one state named for it. The entries SHALL be
enabled only when the active layer can take a destructive edit.

#### Scenario: Preview, cancel, apply on an opened image

- **WHEN** the `tst_image_adjustments` test opens an image, checks the menu, and in a Hue/Saturation dialog drags Lightness to -100, cancels, then repeats and presses OK and undoes
- **THEN** the dialog and direct entries are enabled (Levels… with Ctrl+L, Match Color still disabled), the canvas darkens during the preview, Cancel restores the pixels with no state, OK records one "Hue/Saturation" state, and undo restores the image

#### Scenario: Every dialog opens on its defaults

- **WHEN** the `adjustment_defaults` unit test builds each of the fourteen dialog blocks
- **THEN** each decodes under its CS6 title and every control starts at its default

### Requirement: Direct adjustment commands

Invert, Desaturate, Equalize, and Auto Tone / Auto Contrast / Auto Color SHALL
apply at once to the active pixel layer within the selection, as one state
named for the command, leaving transparency unchanged.

#### Scenario: Invert in a selection, Desaturate, Equalize

- **WHEN** the `tst_image_adjustments` test inverts the left half of a selection, then desaturates and equalizes the image, and the unit tests equalize three greys and invert a layer region
- **THEN** only the selected half inverts, the image turns neutral grey, Equalize spreads the levels present to the ends of the range (a flat image is unchanged), and alpha is never touched

### Requirement: Destructive adjustment dialog work runs off the GUI thread

A destructive adjustment dialog built on the shared `AdjustmentDialog` SHALL
compute its preview from a copy-on-write clone of the live document on a worker
thread, and the GUI thread SHALL update the live layer only when the result
lands. Applying a result SHALL install the worker's composited changed region,
or refresh only the visible section; the GUI thread SHALL NOT composite the
whole layer. Applying a result SHALL record no history. Parameter changes SHALL
coalesce so one worker runs at a time and only the latest result is applied.
Cancel SHALL drop a pending result and restore the pre-dialog pixels
bit-identically. OK SHALL apply the whole layer on a worker as one state named
for the adjustment. The GUI thread SHALL keep processing events while a preview
or an apply runs. A layer-mask target MAY keep the mask-sized synchronous path.

#### Scenario: The event loop stays live during a preview [ia_dialog_worker]

- **WHEN** an adjustment dialog's preview is held in flight by the test seam
- **THEN** a repeating timer keeps firing with no gap over 50 ms and the canvas keeps repainting

#### Scenario: Only the latest values land [ia_dialog_latest]

- **WHEN** a second parameter change arrives while the first preview is being computed
- **THEN** the canvas shows the result for the second change and the first result is not applied

#### Scenario: Cancel restores the pre-dialog pixels [ia_dialog_cancel]

- **WHEN** an adjustment dialog is previewed and then cancelled
- **THEN** the layer and composite are bit-identical to their pre-dialog state and no history state is recorded

#### Scenario: OK applies off the GUI thread [ia_dialog_apply]

- **WHEN** OK is pressed after a preview
- **THEN** the whole layer is adjusted on a worker, one history state named for the adjustment is recorded, and the GUI thread keeps processing events while the worker runs

#### Scenario: A layer-mask target keeps the synchronous path [ia_dialog_mask]

- **WHEN** a destructive adjustment dialog previews with a layer-mask target
- **THEN** the dialog uses the mask-sized synchronous path and Cancel restores the mask exactly

### Requirement: Shadows/Highlights image dialog

The Image menu SHALL expose a destructive adjustment for supported pixel layers. Its dialog SHALL start with the two Amount controls and offer Show More Options to reveal the remaining controls. It SHALL expose Brightness only for Grayscale and Color Correction for color. The preview SHALL use the same full-layer context as the final apply, selection SHALL limit the write, and a successful apply SHALL create one undoable history operation. The expanded operation SHALL be unavailable at 32 bpc.

#### Scenario: Disclosure and mode controls

- **WHEN** the user opens Shadows/Highlights in RGB or Grayscale and enables Show More Options
- **THEN** the eight advanced controls become visible, with Brightness in Grayscale and Color Correction in RGB, and edits to either control reach preview and commit

#### Scenario: Visible units

- **WHEN** the user views the basic and expanded Shadows/Highlights controls
- **THEN** both Amount and Tonal Width fields and both Clip fields show a percent sign to their right, both Radius fields show px, and Color Correction, Brightness, and Midtone Contrast are unitless

#### Scenario: Preview and selected commit

- **WHEN** the user previews and accepts settings with a partial selection
- **THEN** preview and commit agree, changes stay inside the selection, and one undo restores the original samples

#### Scenario: 32-bit refusal

- **WHEN** the active document uses 32 bits per channel
- **THEN** the command is disabled and applying an expanded block through the engine is refused

### Requirement: Match Color canvas feedback

The Match Color command SHALL temporarily use the Eyedropper cursor on the target canvas, display the sampled composite in Info using the existing readout settings, and release the sampler when the dialog finishes. Sampling SHALL leave the active tool and document history unchanged.

#### Scenario: Inspect a target pixel

- **WHEN** the user moves over or clicks the target image during Match Color
- **THEN** the canvas shows the Eyedropper and Info follows the sampled pixel without editing the image

#### Scenario: Adjust a sampled pixel

- **WHEN** the user changes Neutralize or toggles Preview after sampling
- **THEN** Info reflects the visible result at that pixel without another canvas move

#### Scenario: Finish sampling

- **WHEN** the user cancels or accepts Match Color
- **THEN** the active tool resumes ordinary canvas handling and Info reflects the restored or committed image

#### Scenario: Preserve an open color dialog

- **WHEN** Replace Color or Color Range is open
- **THEN** Match Color SHALL remain unavailable until the other dialog closes, preserving its pending edits and canvas sampling

### Requirement: Match Color layout and source feedback

Match Color SHALL identify its destination, nest Image Options inside Destination Image, place Image Statistics below it and put OK, Cancel and Preview on the right. It SHALL show the image supplying statistics and enable selection controls only when applicable.

#### Scenario: Inspect and resize Match Color
- **WHEN** a user opens Match Color and enlarges the dialog
- **THEN** the target shows document, layer, mode and depth, each numeric field stays above its slider and the action column stays to the right

#### Scenario: Switch statistics sources
- **WHEN** a user switches from None to another document, chooses a layer and returns to None
- **THEN** the thumbnail follows the source, Layer shows the disabled target layer for None and selection controls follow the available selections

### Requirement: Match Color sampling with tiled documents

Match Color SHALL keep the target active when the user clicks a different tiled canvas while sampling.

#### Scenario: Click the tiled source before accepting
- **WHEN** a user selects another tiled document as Source, clicks its canvas and accepts Match Color
- **THEN** the original target stays active and receives one adjustment while the source stays unchanged

### Requirement: Modeless Match Color

Match Color SHALL allow normal application and Info interaction, isolate its preview from document edits and list the current document alongside None and other sources.

#### Scenario: Interact with Info during Match Color
- **WHEN** a user opens Match Color, scrolls Info and chooses a readout
- **THEN** the panel responds and shows sampled preview values while the dialog remains open

#### Scenario: Match layers within one document
- **WHEN** the current document is selected by name as Source
- **THEN** Merged and individual layers supply the original pixels even after a preview

#### Scenario: Invalidate a modeless target
- **WHEN** the target is edited, replaced, closed or switched away
- **THEN** the stale dialog releases its preview and sampler without rolling back edits or committing to a different target
