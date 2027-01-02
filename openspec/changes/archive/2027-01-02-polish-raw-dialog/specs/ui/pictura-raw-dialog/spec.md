## ADDED Requirements

### Requirement: Raw slider feedback and direct entry

The dialog SHALL distinguish hovered, active and disabled pointers, show the value extent while preserving Basic track colours and support editing both Lens hue endpoints.

#### Scenario: Range edits stay ordered [raw_lens_edit]
- **WHEN** a user types, steps or drags a Purple or Green Hue limit
- **THEN** the two fields and pointers stay ordered, clamped and synchronized with both setting keys

#### Scenario: Slider feedback [raw_slider_feedback]
- **WHEN** a user changes a Basic slider and presses its pointer
- **THEN** an accent extends from neutral to the pointer below the ramp and the pointer changes appearance while pressed and when disabled

### Requirement: Raw settings and preview actions

The dialog SHALL identify the active panel, offer adjustment defaults and a reset to opening settings, save and load native Pictura presets, and expose Fit and the comparison state.

#### Scenario: Reset and defaults [raw_dialog_reset]
- **WHEN** panel defaults are requested and then Reset is clicked
- **THEN** defaults affect only that panel and Reset restores the full opening settings

#### Scenario: Reusable presets [raw_dialog_file_preset]
- **WHEN** settings are saved, changed and loaded, then an invalid preset is loaded
- **THEN** the saved settings and controls return and the invalid file leaves them untouched

#### Scenario: Preview actions [raw_dialog_fit]
- **WHEN** Fit is clicked after zooming and comparison is toggled
- **THEN** zoom returns to Fit and the control identifies Before or After
