# imaging/hue-saturation-model Specification

## Purpose
Define the Hue/Saturation absolute Colorize mode, its PSD `hue2` round-trip, and the validated range-band geometry shared by the dialog and adjustment layers.

## Requirements

### Requirement: Colorize mode

The Hue/Saturation adjustment SHALL support an absolute Colorize mode. In
Colorize mode the system MUST replace each pixel's hue and saturation with the
stored absolute colorize values while preserving the pixel's HSL lightness,
and MUST apply the colorize lightness blend. Master and per-range edits SHALL
be ignored. The absolute colorize hue MUST span `0..=360` degrees, saturation
`0..=100` percent, and lightness `-100..=100` percent, and out-of-range values
MUST be rejected.

#### Scenario: Colorize is absolute and ignores relative edits [hue_colorize_absolute]

- **WHEN** Colorize is applied to a colored patch with absolute hue 120,
  saturation 100, lightness 0, while Master and range edits are also present
- **THEN** every non-neutral pixel takes hue 120, saturation 100, and its
  original HSL lightness, independent of the Master and range values

#### Scenario: Colorize hue zero is red [hue_colorize_red]

- **WHEN** Colorize is applied with hue 0 and positive saturation
- **THEN** the result has red as its dominant channel and preserves the
  original lightness

### Requirement: Colorize and band PSD round-trip

The `hue2` block SHALL round-trip the Colorize flag, the three colorization
values, and each range's four band degrees plus H/S/L edits, preserving each
range's slot and a moved band that carries no edit. A set Colorize flag with an
all-zero colorization triple and no Kooka marker MUST decode as Colorize off so
legacy Kooka files remain relative; blocks written by the encoder MUST carry the
marker so an all-zero triple stays Colorize on. Range-band edits MUST validate
cyclic order, reject all-zero bands, and reject malformed geometry.

#### Scenario: Colorize and custom bands survive hue2 [hue_colorize_psd]

- **WHEN** a Hue/Saturation block with Colorize enabled and a custom range band
  is encoded and decoded
- **THEN** the decoded adjustment carries the same Colorize values, range
  settings, and band degrees

#### Scenario: Band geometry round-trips and validates [hue_band_psd]

- **WHEN** a valid custom range band is set on a Hue/Saturation block
- **THEN** the updated block decodes with that band, and an out-of-order or
  out-of-range band is refused without changing the block

#### Scenario: Band weight wraps and ramps [hue_band_weight]

- **WHEN** the Reds default band is evaluated across hue 0, 350, 330, 30, and
  120 degrees
- **THEN** the weights are 1, 1, 0.5, 0.5, and 0 respectively

### Requirement: Band edit helper

The renderer SHALL expose a validated band reader and setter for Hue/Saturation
blocks so the shell can edit one range's four degree values without decoding
and rebuilding the whole adjustment.

#### Scenario: Band edits update and validate the block [hue_band_edit]

- **WHEN** the band setter is called for a valid slot and cyclic band, and then
  for an invalid band
- **THEN** the valid edit is stored and readable, and the invalid edit returns
  no block
