## ADDED Requirements

### Requirement: Healing Brush tip geometry and input controls

The Healing Brush canvas picker SHALL expose diameter, hardness, spacing, angle, roundness and size control. Healing dabs SHALL use the chosen geometry and size input. Pen Pressure and Stylus Wheel SHALL use their available tablet signals and unavailable controls SHALL visibly indicate their fallback.

#### Scenario: Edit the healing tip [healing_tip_picker]
- **WHEN** the canvas picker opens and the user edits tip geometry and chooses a size input
- **THEN** the controls show the active tip and indicate unavailable device input

#### Scenario: Paint with a configured healing tip [healing_tip_dabs]
- **WHEN** a healing stroke uses a narrow rotated tip, sparse spacing or a reduced pressure multiplier
- **THEN** the accumulated healing coverage follows the geometry and pressure

### Requirement: Compact Healing Brush source and solver controls

Healing Brush SHALL expose a resizable thumbnail chooser for patterns, Clone Source panel presentation, Sample and Ignore Adjustment Layers, Angle, Pressure Size and Diffusion in its options bar. Diffusion SHALL be adjustable from 1 to 7 while Use Legacy is off and smooth the repair more at larger values.

#### Scenario: Choose a pattern [healing_thumbnail_pattern]
- **WHEN** the user opens, resizes and selects from the pattern chooser
- **THEN** it shows thumbnail-only tiles with accessible names and preserves the selected preset payload

#### Scenario: Present Clone Source [healing_clone_presentation]
- **WHEN** the user presses the Clone Source control
- **THEN** it reveals the existing docked panel or toggles its rail flyout without duplicating or hiding an already presented full-size dock

#### Scenario: Adjust diffusion [healing_diffusion]
- **WHEN** Use Legacy is disabled and the Diffusion value is increased
- **THEN** the covered repair retains less high-frequency variation than at the low value and preserves alpha

### Requirement: Healing Brush canvas source gestures

Alt-click on the canvas in Sampled mode SHALL set the current shared Clone Source slot without painting, changing foreground color, or recording history. In Pattern mode Alt-click SHALL neither change the sampled slot nor paint.

#### Scenario: Alt-click in both source modes [healing_sample_pointer]
- **WHEN** the user Alt-clicks with Sampled or Pattern selected
- **THEN** Sampled updates the slot and Pattern leaves it unchanged, and neither creates a history entry
