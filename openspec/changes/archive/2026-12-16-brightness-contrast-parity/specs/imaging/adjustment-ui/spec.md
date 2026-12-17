## MODIFIED Requirements

### Requirement: Adjustment encoders in pictura-render

`pictura-render` SHALL provide encoder functions that build the raw
`AdjustmentData` for the adjustment subset it decodes, next to the decoder:
Invert (`nvrt`), Posterize (`post`), Threshold (`thrs`), BrightnessContrast
(`CgEd` for the normal curve, and `brit` from the legacy encoder), and
HueSaturation (`hue2`). Each encoder's output MUST round-trip through
`decode_adjustment`, and out-of-range inputs MUST be clamped to the decoder's
accepted range. The encoders MUST NOT introduce a dependency on Qt or any GUI
crate, so `pictura-core` remains dependency-free.

#### Scenario: Each encoder round-trips through the decoder

- **WHEN** each encoder is called with in-range parameters and its output is
  passed to `decode_adjustment`
- **THEN** the decoded `Adjustment` matches the intended variant and parameters

#### Scenario: Out-of-range inputs are clamped

- **WHEN** an encoder is called with values outside its accepted range
- **THEN** the emitted `AdjustmentData` decodes to the range's boundary value
  rather than being rejected
