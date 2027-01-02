## ADDED Requirements

### Requirement: Effective Raw detail controls

The CPU adjustment pass SHALL respond to fractional sharpening radii and independent noise reduction refinements while preserving alpha and inactive behavior.

#### Scenario: Fractional radius [raw_fractional_radius]
- **WHEN** sharpening an edge with two distinct fractional radii in the same integer rounding interval
- **THEN** the resulting edge profiles differ and alpha stays unchanged

#### Scenario: Noise refinements [raw_noise_refinements]
- **WHEN** luminance detail, luminance contrast, color detail and color smoothness are varied individually on textured color edges
- **THEN** each affects the rendered pixels when its parent is active and leaves pixels unchanged when that strength is zero

### Requirement: Effective Raw grain and vignette controls

The CPU adjustment pass SHALL render distinct grain scales, grain roughness, vignette shapes and vignette styles deterministically.

#### Scenario: Grain scale and roughness [raw_grain_shape]
- **WHEN** grain size and roughness vary independently at positive strength, including sizes below 25
- **THEN** the grain pattern responds to each control and repeating the settings reproduces the same pixels

#### Scenario: Vignette shape and styles [raw_vignette_styles]
- **WHEN** roundness, style and highlight protection vary over a fixture with bright and colored edges
- **THEN** shape and the three styles produce distinct results and highlight protection affects only darkening in the two priority styles

### Requirement: Reproducible Raw corrections

Additional global controls SHALL survive descriptor, settings text and XMP transport and apply deterministic approximations using the stored parameters.

#### Scenario: Persist global corrections [raw_global_transport]
- **WHEN** settings include texture, a local profile, optical correction amounts and a later process
- **THEN** reloading the serialized settings preserves the applied parameters

#### Scenario: Apply global corrections [raw_global_processing]
- **WHEN** profile gains, texture, aberration correction, optical amounts or a process-dependent tone parameter vary
- **THEN** each active control affects the corresponding image content and default settings remain neutral
