# imaging/clarity-dehaze-layer Specification

## Purpose

Define the combined non-destructive Clarity and Dehaze adjustment and its editable storage.

## Requirements

### Requirement: Reversible Clarity and Dehaze edits

The system SHALL offer a Clarity and Dehaze layer with independent integer Properties sliders from −100 to +100, initially zero. The CPU SHALL preserve alpha and apply a midtone contrast curve followed by a haze contrast and black-point adjustment. These are pointwise approximations without spatial detail extraction or atmospheric modelling.

#### Scenario: Signed controls [clarity_controls]

- **WHEN** each control is varied independently on a midtone ramp
- **THEN** positive and negative amounts increase and decrease midtone spread respectively, zero is identity and alpha stays unchanged

#### Scenario: Masked backdrop [clarity_composite]

- **WHEN** a layer with nonzero controls is composited over pixels
- **THEN** the visible result changes and a black mask restores the original result

### Requirement: Editable project storage

The system SHALL persist the layer in PSD and PSB using project-owned key `PkCD`, a big-endian unsigned 16-bit version 1 followed by big-endian signed 16-bit Clarity and Dehaze. Adobe layer interchange is outside scope.

#### Scenario: Save and reopen [clarity_reopen]

- **WHEN** the user creates the layer, edits both controls, saves and reopens a PSD
- **THEN** both values and the composite persist and further edits remain undoable

#### Scenario: Private block round trip [clarity_storage]

- **WHEN** PSD and PSB carry valid, truncated, unsupported-version or out-of-range blocks
- **THEN** valid values decode and invalid blocks remain opaque, with the original payload preserved
