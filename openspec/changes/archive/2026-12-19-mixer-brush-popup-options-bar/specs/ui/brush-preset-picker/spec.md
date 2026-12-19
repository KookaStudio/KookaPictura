## ADDED Requirements

### Requirement: Compact Mixer Brush picker

The Brush Preset picker SHALL present a compact variant for the Mixer Brush with the preview, Size and Hardness rows and sliders, shared tip geometry fields, and Size Control, hiding the preset grid and preset name. The compact variant SHALL use the shared PaintOptions and dismiss like the common picker.

#### Scenario: Compact Mixer picker layout [bpp_mixer_compact]
- **WHEN** the Brush Preset picker is opened with the Mixer Brush active
- **THEN** the preview, Size, Hardness, Spacing, Angle, Roundness, and Size Control are visible, the preset grid is hidden, and the preview shows the current tip

#### Scenario: Compact Mixer picker follows shared tip edits [bpp_mixer_live]
- **WHEN** the shared brush options change outside the compact picker or a compact field changes
- **THEN** the compact controls and the canvas brush preview mirror the current brush tip

#### Scenario: Compact Mixer picker pressure warning [bpp_mixer_warning]
- **WHEN** a pressure-based Size Control is chosen without tablet pressure
- **THEN** the warning icon appears beside the Size Control and disappears when pressure is available or Off is chosen
