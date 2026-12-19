## ADDED Requirements

### Requirement: Layer and Smart Filter mask targets have distinct indicators

The Layers panel SHALL mark the targeted raster layer mask or Smart Filter mask active on its own thumbnail and clear the other mask's indicator.

#### Scenario: The owning layer also has a raster mask [sfcm_distinct_mask_targets]

- **WHEN** the user clicks the Smart Filter mask thumbnail of a Smart Object with a raster layer mask
- **THEN** only the Smart Filter mask thumbnail has the active mask indicator

### Requirement: Shift-click independently bypasses the Smart Filter mask

Shift-clicking the filter mask thumbnail SHALL toggle its enabled state as one undoable edit, display a red cross while disabled, and leave the filter stack's enabled state and stored mask samples intact.

#### Scenario: A filter mask is disabled and re-enabled [sfcm_shift_mask_bypass]

- **WHEN** the user Shift-clicks a mask that hides part of an enabled filter stack and then Shift-clicks it again
- **THEN** the filter applies without the mask after the first click and the thumbnail shows the disabled state, and the second click restores the previous composite and removes the disabled state
