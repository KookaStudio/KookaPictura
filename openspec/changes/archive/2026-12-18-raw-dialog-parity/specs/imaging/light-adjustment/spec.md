## ADDED Requirements

### Requirement: Light tone band weights preserve endpoints

The shared Light tone kernel SHALL weight Shadows by a bell that vanishes at
black and mid-grey, Highlights by a smooth upper-range weight, Whites by a
smooth white-end gain, and Blacks by a bottom-range offset, so a positive
Shadows setting does not lift pure black into a washed output. The CPU and WGSL
routes SHALL keep the same formula.

#### Scenario: Shadow and highlight bands keep black black [light_tone_bands_preserve_black]

- **WHEN** a grey ramp including pure black and near-white is rendered with Highlights -33, Shadows 28, Whites 0 and Blacks -19
- **THEN** pure black remains zero, a lower midtone rises, and an upper tone falls
