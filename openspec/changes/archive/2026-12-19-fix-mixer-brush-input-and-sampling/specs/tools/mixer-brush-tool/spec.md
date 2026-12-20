## ADDED Requirements

### Requirement: Mixer Brush device input changes dab diameter

The Mixer Brush SHALL apply the selected Pen Pressure or Stylus Wheel size control and its configured minimum diameter to rendered dabs.

#### Scenario: Mixer dab width responds to device input [mx_dab_size_input]

- **WHEN** a Mixer Brush paints dabs at different values of the configured pressure or wheel control
- **THEN** the painted widths follow the size control in both modes

### Requirement: Mixer Brush loads paint within the tip

Alt-click SHALL weight the visible composite by the brush tip's coverage. Transparent covered pixels SHALL leave the previous load intact when no covered pixel contributes visible color. The varying load SHALL retain at most 64 samples per side.

#### Scenario: An opaque pixel outside the tip does not load paint [mx_load_tip_coverage]

- **WHEN** a narrow tip samples transparent pixels with opaque colors outside its coverage
- **THEN** the previous load remains and a later sample with visible tip coverage reflects only the covered color

#### Scenario: Large sampled loads remain compact [mx_load_banded]

- **WHEN** a large tip samples paint in varying mode
- **THEN** the load contains the covered color and has at most 64 samples per side
