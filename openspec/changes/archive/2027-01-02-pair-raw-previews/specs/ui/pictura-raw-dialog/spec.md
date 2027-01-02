## ADDED Requirements

### Requirement: Paired Raw previews
The comparison control SHALL cycle through stacked, side-by-side and single views with shared zoom and pan.

#### Scenario: Complete images [raw_pair_fit]
- **WHEN** the user enters comparison at Fit and cycles the view
- **THEN** Before appears above After with divider labels, followed by a horizontal pair and a single image, with both paired images complete and centred

#### Scenario: Locked navigation [raw_pair_navigation]
- **WHEN** the user zooms at equivalent image coordinates in either view and pans
- **THEN** both previews show the same region and respond to the same movement

### Requirement: Raw zoom popup
The zoom field SHALL provide grouped percentage presets, Fit in View and a checkable Scrubby Zoom option.

#### Scenario: Menu and zoom gesture [raw_zoom_popup]
- **WHEN** the user opens the chevron, selects a preset, toggles Scrubby Zoom, drags and chooses Fit in View
- **THEN** the menu offers 6%, 12%, 25%, 33%, 50%, 66%, 100%, 200%, 300%, 400%, 800% and 1600%, dragging changes zoom continuously only when enabled and Fit restores the complete view
