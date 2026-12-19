# hdr-toning Specification

## Purpose
The Exposure and Gamma tone-map operator for high-dynamic-range images.

## Requirements

### Requirement: Exposure and Gamma tone-map operator

The system SHALL provide
`pictura_adjust::hdr_toning::exposure_gamma(samples: &[f32], params:
ExposureGamma) -> Result<Vec<f32>, AdjustError>`, where `ExposureGamma` carries
`exposure_ev: f64` and `gamma: f64`. It SHALL apply, elementwise in linear light,
`gain = 2^exposure_ev` and output `sign(x·gain)·|x·gain|^(1/gamma)`, so a value
above `1.0` is not clamped, `0` maps to `0`, and a negative input keeps its sign.
`exposure_ev = 0` with `gamma = 1.0` SHALL be the identity. The operator SHALL
return `AdjustError::InvalidParams` when `exposure_ev` is not finite or `gamma`
is not finite or not strictly positive, and MUST NOT panic on any input.

#### Scenario: Identity at zero exposure and unit gamma

- **WHEN** `exposure_gamma` is called with `exposure_ev = 0.0` and `gamma = 1.0`
- **THEN** the output equals the input within floating-point tolerance

#### Scenario: The documented formula applies above 1.0

- **WHEN** a sample `2.0` is toned with `exposure_ev = 1.0` and `gamma = 2.0`
- **THEN** the output is `(2.0·2)^(1/2) = 2.0` and no pre-clamp to `1.0` occurs

#### Scenario: Zero and negative samples are defined

- **WHEN** the input contains `0.0` and a negative value
- **THEN** `0.0` maps to `0.0` and the negative value stays negative with no NaN

#### Scenario: Bad parameters are rejected

- **WHEN** `gamma` is `0`, negative, or NaN, or `exposure_ev` is NaN or infinite
- **THEN** `exposure_gamma` returns `AdjustError::InvalidParams` and does not panic

### Requirement: Local Adaptation HDR Toning operator

The system SHALL provide a deterministic Local Adaptation tone-mapping operator over a planar 8-bit RGB(A) buffer, parameterised by edge-glow radius (`1..=500`), strength (`0.01..=4.0`), gamma (`0.01..=9.99`), exposure (`-5.0..=5.0`), detail (`-100..=300`), and shadow, highlight, vibrance, and saturation (each `-100..=100`). It SHALL blur a copy of the colour planes to a local base, split log-luminance into a magnitude-gated detail term, compress the base about the mean log-luminance pivot using the gamma, apply exposure, recover shadows and highlights, roll off the shoulder and toe, add the luminance delta to all colour channels, and gate the vibrance/saturation adjustment by the original saturation. Alpha SHALL be preserved, and an out-of-range parameter SHALL be rejected with a filter error and no mutation. The shoulder and toe roll-off SHALL be continuous and monotone in the tone target, saturating at white above `1.0` and at black below `0.0`, so a smooth input ramp never steps down or jumps where it crosses either bound; the HDR Conversion Local Adaptation method SHALL share the same roll-off.

#### Scenario: A non-uniform image is tone-mapped and alpha preserved

- **WHEN** the operator runs on a non-uniform RGBA buffer with default parameters
- **THEN** the colour planes change and the alpha plane is bit-identical

#### Scenario: Out-of-range parameters are rejected

- **WHEN** any parameter lies outside its documented range
- **THEN** the operator returns an error and leaves the buffer unchanged

#### Scenario: The shoulder and toe roll off without a step [rolloff_continuous]

- **WHEN** the roll-off is sampled across tone targets from `-2` to `4`, and the 8-bit operator and the f32 Local Adaptation method run on a smooth ramp whose exposed highlights cross white
- **THEN** every output is in `0..=1`, never decreases along the ramp, and no neighbouring step exceeds the ramp's own step (the old shoulder dropped by `0.15` just past white), and the ramp's bright end reaches white

### Requirement: HDR Toning dialog with CS6 presets

`Image ▸ Adjustments ▸ HDR Toning` SHALL open a dialog exposing the nine Local Adaptation controls and a preset list containing CS6's presets (`Default`, `City Twilight`, `Flat`, `Monochromatic Artistic`, `Monochromatic High Contrast`, `Monochromatic Low Contrast`, `Monochromatic`, `More Saturated`, `Photorealistic High Contrast`, `Photorealistic Low Contrast`, `Photorealistic`, `RCS`, `Saturated`, `ScottS`, `Surrealistic High Contrast`, `Surrealistic Low Contrast`, `Surrealistic`) plus `Custom`. Selecting a preset SHALL load all nine controls with the preset's values. The dialog SHALL preview on the canvas without recording history, OK SHALL commit one history state named `HDR Toning`, and Cancel SHALL restore the pre-dialog pixels bit-identically.

#### Scenario: Selecting a preset populates the controls

- **WHEN** a listed preset is chosen in the dialog
- **THEN** the nine controls show that preset's values

#### Scenario: Apply commits one state and cancel restores

- **WHEN** the dialog is accepted after previewing, or cancelled after previewing
- **THEN** OK records exactly one `HDR Toning` history state, and Cancel restores the pre-dialog pixels bit-identically

### Requirement: Local Adaptation Toning Curve

`pictura_core::HdrToningParams` SHALL carry an optional Toning Curve of 256
output samples in `0..=1` over a normalised EV axis; `None` SHALL be the
identity and leave every Local Adaptation result unchanged. The EV axis SHALL
span whole EVs from `floor(log2(min luminance))` to `ceil(log2(max
luminance))`, with luminance floored at `2^-12` and a span of at least 1 EV.
Both Local Adaptation operators (the 8-bit HDR Toning filter and the f32 HDR
Conversion method) SHALL, when a curve is present, remap each pixel's
luminance through the curve on that axis, interpolating linearly between
samples, and scale its colour channels by the resulting gain before the
base/detail tone map. Alpha SHALL be preserved. A curve with a sample outside
`0..=1` or not finite SHALL be refused like an out-of-range parameter. The
remap is an approximation of CS6's closed operator.

#### Scenario: The EV axis spans whole EVs [toning_axis]

- **WHEN** the axis is built from luminances `0.3` and `5.0`, from a single
  luminance `1.0`, and from luminances that include `0.0`
- **THEN** the first spans `-2..=3` EV, the second spans one EV, and the third
  starts at `-12` EV

#### Scenario: The identity curve changes nothing [toning_identity]

- **WHEN** the gain is computed with an identity curve for luminances across
  the axis, and Local Adaptation runs with an identity-sample curve
- **THEN** every gain is `1` within floating-point tolerance and the operator
  output equals the output with no curve

#### Scenario: A curve remaps luminance on the EV axis [toning_remap]

- **WHEN** a curve that raises its midpoint is applied to luminances at the
  axis ends and at its middle
- **THEN** the end luminances are unchanged and the middle luminance is raised
  to the EV the curve names

#### Scenario: The histogram bins every sample on the axis [toning_histogram]

- **WHEN** the Toning Curve histogram is built from a set of luminances
- **THEN** its bins sum to the sample count and the lowest and highest
  luminances fall in the first and last bins

#### Scenario: Local Adaptation applies the curve before the tone map [toning_applies]

- **WHEN** the 8-bit HDR Toning filter and the f32 Local Adaptation method run
  on a ramp with a midpoint-raising curve and with no curve
- **THEN** the curved output is brighter in the midtones, alpha is identical,
  and both operators accept the curve

#### Scenario: A bad curve is refused [toning_refused]

- **WHEN** a curve sample is negative, above `1`, or NaN
- **THEN** both operators return an invalid-parameter error

### Requirement: Toning Curve page in the Local Adaptation dialogs

The HDR Toning dialog and the HDR Conversion dialog's Local Adaptation page
SHALL show a Toning Curve page: an editable curve over the source's
luminance histogram on the EV axis with a red tick at every EV, Input and
Output fields for the selected point, a Corner checkbox, and Reset. The
histogram SHALL be read from the source before any preview. Corner SHALL
apply to the selected interior point only: a corner point SHALL join its
neighbours with an angle while the other points stay on the slope-limited
monotone spline, and Corner SHALL be disabled when no interior point is
selected. The page SHALL send an identity curve as no curve. In the HDR
Toning dialog, editing the curve SHALL drop the preset to Custom, selecting a
preset SHALL reset the curve to identity, and the previewed and applied
result SHALL include the curve.

#### Scenario: Corner is per point [corner_per_point]

- **WHEN** a curve has two interior points and Corner is set on one of them
- **THEN** the curve turns at an angle at that point (straight from the black
  endpoint to it), the other point stays smooth, and removing the corner point
  drops its flag

#### Scenario: The page shows the EV histogram [ev_histogram]

- **WHEN** the page receives a histogram spanning `-3..=2` EV
- **THEN** the curve shows those bins with five EV intervals ticked

#### Scenario: Corner follows the selection and Reset clears [corner_selection]

- **WHEN** no point, an endpoint, and an interior point are selected in turn,
  and Reset is clicked after an edit
- **THEN** Corner is enabled only for the interior point, the page's curve is
  empty at identity and not after the edit, and Reset restores identity with
  no corners

#### Scenario: HDR Toning presets and the curve [toning_dialog_presets]

- **WHEN** the HDR Toning dialog's curve is edited, and then a preset is
  selected
- **THEN** the edit drops the preset to Custom and the preset resets the curve
  to identity

#### Scenario: HDR Toning applies the curve [toning_dialog_applies]

- **WHEN** the HDR Toning dialog is accepted with an edited curve, and the
  same image is accepted with the identity curve
- **THEN** both record one `HDR Toning` state and the results differ
