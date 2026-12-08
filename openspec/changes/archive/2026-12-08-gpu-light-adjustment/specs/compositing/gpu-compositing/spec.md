## ADDED Requirements

### Requirement: Light adjustment layers match the CPU on the GPU

The GPU compositor SHALL apply a Light adjustment layer inline, porting the
CPU's `LightKernel`: the Exposure gain in linear light, the Hermite Contrast
curve about mid-grey, and the Highlights / Shadows / Whites / Blacks bands over
the RGB mean, each skipped when its control is 0, with the result rounded to 8
bits. The GPU output MUST match `composite_rgba` within ±1 LSB per channel. The
CPU kernel remains the oracle and MUST NOT change.

#### Scenario: Light matches the CPU [gpu_light_parity]

- **WHEN** an 8-bit document holds a visible Light layer with any mix of the six
  controls, including their range limits, over a full-range pixel layer
- **THEN** `composite` reports `Backend::Gpu` and its result matches
  `composite_rgba` within ±1 LSB

#### Scenario: A masked Light layer is gated like the CPU [gpu_light_masked]

- **WHEN** the Light layer carries a raster mask and reduced opacity
- **THEN** the GPU result matches the CPU within ±1 LSB

#### Scenario: Pictura Raw's Basic stage is unchanged [gpu_light_raw_unchanged]

- **WHEN** Pictura Raw's Basic stage renders after this change
- **THEN** its output still equals the Light kernel's, byte for byte
