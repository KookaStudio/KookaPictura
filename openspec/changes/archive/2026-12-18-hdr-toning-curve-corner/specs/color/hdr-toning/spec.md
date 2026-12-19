## ADDED Requirements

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
