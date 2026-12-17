# codec/psd-brightness-contrast Specification

## Purpose
How Brightness/Contrast adjustment layers are read from and written to PSD files (the `brit` and `CgEd` blocks), so normal and legacy layers round-trip with Photoshop CS6.

## Requirements

### Requirement: Brightness/Contrast layers read from brit and CgEd

When a layer carries a `CgEd` block next to `brit`, the PSD reader SHALL take
the layer's Brightness/Contrast from `CgEd`: brightness `Brgh`, contrast
`Cntr`, and Use Legacy `useLegacy`. The `CgEd` block SHALL become the layer's
adjustment and SHALL NOT also be kept as an unmodelled block. A layer with
`brit` and no `CgEd` SHALL open as legacy with the values in `brit`.

#### Scenario: A CgEd layer opens in normal mode [psdbc_read_cged]

- **WHEN** `pictura-codec::cged_brightness_contrast_reads_values_and_flag`
  reads layers whose zeroed `brit` is followed by `CgEd` with useLegacy false,
  and then true
- **THEN** each decodes to the `CgEd` brightness and contrast with the matching
  Use Legacy flag, and no `CgEd` remains among the unmodelled blocks

#### Scenario: A brit-only layer opens as legacy [psdbc_read_legacy]

- **WHEN** `pictura-codec::brit_only_brightness_contrast_reads_as_legacy` reads
  a layer that has only `brit` (35, 0)
- **THEN** it decodes to brightness 35, contrast 0 with Use Legacy on

#### Scenario: The owner's Photoshop file [psdbc_photoshop_file]

- **WHEN** `pictura-codec::photoshop_brightness_contrast_layers_decode` opens
  `bc-layers.psd` under `PICTURA_BC_CORPUS` (and skips when it is unset)
- **THEN** the normal layer decodes to 0/29 with Use Legacy off, and the legacy
  layer decodes to 35/0 with Use Legacy on

### Requirement: Brightness/Contrast layers written in Photoshop's form

The PSD writer SHALL write a normal Brightness/Contrast layer as an 8-byte
zeroed `brit` followed by `CgEd`: version 16, then a `null` descriptor with
`Vrsn` 1, `Brgh`, `Cntr`, `means`, `Lab `, `useLegacy` false, and `Auto`. It
SHALL write a legacy layer as `brit` holding brightness, contrast, and mean
(127 when none is known), with no `CgEd`.

#### Scenario: Normal layers write zeroed brit then CgEd [psdbc_write_modern]

- **WHEN** `pictura-codec::modern_brightness_contrast_writes_zeroed_brit_and_cged`
  saves a normal 40/20 layer and re-reads the raw layer blocks
- **THEN** a zeroed 8-byte `brit` comes first, then a `CgEd` whose descriptor
  holds `Brgh` 40, `Cntr` 20, and `useLegacy` false, and a re-read decodes 40/20
  normal

#### Scenario: Legacy layers write brit alone [psdbc_write_legacy]

- **WHEN** `pictura-codec::legacy_brightness_contrast_writes_brit_only` saves a
  legacy −28/75 layer and re-reads the raw layer blocks
- **THEN** `brit` holds −28 and 75, there is no `CgEd`, and a re-read decodes
  −28/75 legacy
