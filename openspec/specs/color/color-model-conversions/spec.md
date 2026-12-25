# color/color-model-conversions Specification

## Purpose
Defines the engine-owned scalar colour-model conversions: sRGB to and from Lab and
sRGB to and from CMYK. Every colour readout and colour entry field in the shell
uses them, so all readouts agree with each other and with the colour-management
engine.

## Requirements

### Requirement: sRGB and Lab convert through the D50 connection space

The engine SHALL convert an 8-bit sRGB triple to CIELAB relative to the D50 ICC
profile connection space, adapting from sRGB's D65 white with the Bradford
transform. It SHALL convert Lab back to sRGB by the inverse path, clamped to
0–255. The result SHALL agree with the colour-management engine's own sRGB→Lab
(D50) transform within one unit in L, a and b across a sweep of the 8-bit
sRGB cube. Lab SHALL be reported as L in 0–100 and a, b in −128…+127.

#### Scenario: White is L 100 neutral [lab_white]

- **WHEN** sRGB `(255, 255, 255)` is converted to Lab
- **THEN** the result rounds to `L 100, a 0, b 0`

#### Scenario: Known primaries match the connection space [lab_known_values]

- **WHEN** sRGB red `(255, 0, 0)` is converted to Lab
- **THEN** the result is within one unit of the colour-management engine's D50 Lab
  for the same colour (about `L 54, a 81, b 70`)

#### Scenario: Lab round-trips to the same sRGB [lab_round_trip]

- **WHEN** a sweep of 8-bit sRGB triples is converted to Lab and back without
  rounding Lab
- **THEN** each channel equals the original within one level

#### Scenario: Out-of-gamut Lab clamps [lab_clamps]

- **WHEN** a Lab value outside the sRGB gamut, such as `L 50, a 127, b −128`, is
  converted to sRGB
- **THEN** every channel is clamped to 0–255 and none wraps

### Requirement: CMYK values come from the CMYK working profile

The engine SHALL convert sRGB to CMYK and back through the CMYK working profile
and the Color Settings conversion options — the rendering intent and the
black-point-compensation flag — which default to relative colorimetric with
black-point compensation. Dither SHALL NOT apply: this conversion produces one
colour, not a plane, and the ordered dither pattern is spatial. The engine SHALL
NOT use a fixed `1 − max(R, G, B)` formula. Components SHALL be percentages in
0–100. Until Color Settings exposes a CMYK working-space choice, the working
profile SHALL be the bundled coated CMYK profile. Every CMYK readout, CMYK field
edit, gamut alert, and closest printable colour SHALL convert through the one
working CMYK profile and the one set of conversion options that Color Settings
installs.

#### Scenario: White has no ink [cmyk_white]

- **WHEN** sRGB `(255, 255, 255)` is converted to CMYK
- **THEN** every component rounds to 0

#### Scenario: Black uses the profile's rich black [cmyk_black_profile]

- **WHEN** sRGB `(0, 0, 0)` is converted to CMYK
- **THEN** the result equals the working profile's transform of black and is not
  the naive `0, 0, 0, 100`

#### Scenario: CMYK round-trips in gamut [cmyk_round_trip]

- **WHEN** an in-gamut sRGB colour is converted to CMYK and back
- **THEN** each channel is within the profile's round-trip tolerance of the
  original

#### Scenario: Every conversion follows the installed profile [cmyk_installed_profile]

- **WHEN** a working CMYK profile other than the bundled coated one is installed
- **THEN** the CMYK readout, the CMYK edit, the gamut test, and the closest
  printable colour each equal that profile's conversion

#### Scenario: Picker fields use the installed pair [cmyk_fields_installed_pair]

- **WHEN** the picker shows a colour
- **THEN** its C, M, Y and K fields and the shared readout conversion equal the
  picker's working-profile projection of that colour

#### Scenario: Every conversion follows the installed options [cmyk_installed_options]

- **WHEN** the Color Settings rendering intent or black-point compensation changes
- **THEN** the CMYK readout, the CMYK edit, the gamut test, and the closest
  printable colour each equal that option's conversion

### Requirement: Colour readouts and fields use the shared conversions

The colour picker's Lab and CMYK fields and the Info panel's Lab, CMYK and Total
Ink readouts SHALL take their values from the shared conversions. No shell
component SHALL keep its own Lab or CMYK formula. HSB stays the standard
cylindrical transform of the RGB value.

The Channels panel's ink thumbnails are not readouts. They show the document's
plate split, the same split that channel-to-selection uses, and SHALL take it
from the engine's single plate derivation rather than a shell formula.

#### Scenario: Picker and Info panel show the same Lab [lab_picker_info_agree]

- **WHEN** the picker holds a colour and the Info panel samples a pixel of the
  same sRGB value in Lab mode
- **THEN** both show the same rounded L, a and b

#### Scenario: Editing Lab in the picker updates RGB through the engine [picker_lab_edit]

- **WHEN** the user types Lab values into the picker
- **THEN** the RGB and hex fields show the shared conversion's sRGB for that Lab

#### Scenario: Picker CMYK matches the Info panel [cmyk_picker_info_agree]

- **WHEN** the picker holds a colour and the Info panel samples the same sRGB
  value in CMYK mode
- **THEN** both show the same rounded C, M, Y and K

#### Scenario: Channels panel thumbnails match channel-to-selection [channels_plate_source]

- **WHEN** a CMYK-mode or Multichannel document's Channels panel renders its ink
  thumbnails
- **THEN** each thumbnail's grey values equal the engine's plate values for that
  row, the same values a Ctrl-click on the row loads as a selection, and are
  unchanged from before the move

### Requirement: Engine operations can select a Lab reference white

The shared unit sRGB to Lab conversion and its inverse SHALL accept an explicit D50 or D65 white point. Existing Lab readouts SHALL retain D50. Match Color SHALL use D65 for both statistics and transfer.

#### Scenario: Saturated red distinguishes the two whites [lab_reference_white]
- **WHEN** unit red is converted using each white and inverted using the same white
- **THEN** D50 rounds to Lab (54, 81, 70), D65 rounds to (53, 80, 67), and each returns red within one byte level per channel

#### Scenario: Match Color retains its statistics [match_color_d65]
- **WHEN** Match Color computes statistics for opaque red and applies a fixed transfer between coloured samples
- **THEN** the red mean equals D65 Lab and the output bytes equal the existing D65 transfer result

### Requirement: Engine operations share cylindrical colour conversions

The engine SHALL expose RGB conversions to and from HSL and HSV with hue in degrees and other components in the unit interval. Grey inputs SHALL produce zero hue and saturation.

#### Scenario: Hue and brightness retain their model semantics [cylindrical_models]
- **WHEN** magenta and mid-grey are converted to both models and back
- **THEN** magenta has hue 300°, lightness 0.5 and value 1, grey has zero hue and saturation, and both round-trip to the original bytes

### Requirement: Rec.601 luma preserves the input sample scale

Shared Rec.601 luma SHALL weight encoded RGB by 0.299, 0.587 and 0.114 respectively. Floating results SHALL retain the input scale without quantization. Byte output SHALL round the computed double-precision luma to nearest with halves up and clamp to 0 through 255.

#### Scenario: Luma rounds only for byte output [rec601_sample_scale]
- **WHEN** red is evaluated on unit and byte scales
- **THEN** floating results are approximately 0.299 and 76.245 respectively and the byte result is 76
