# tools/pen-option-popovers Specification

## Purpose
Expose Pen and Freeform Pen appearance, path commands, and display settings in
compact popovers. The controls follow the current drawing mode and editable
target, and supported component spacing and stacking edits can be undone.

## Requirements

### Requirement: Pen appearance popovers
The Pen and Freeform Pen Shape mode SHALL provide thumbnail appearance popovers with source controls and a palette, a select-style line sample with stroke options, and a horizontal proportions link.

#### Scenario: Shape appearance popovers
- **WHEN** the user inspects Pen Shape mode options
- **THEN** Fill and Stroke open visual selectors, stroke style opens line samples and alignment, and the proportions control uses the horizontal link

### Requirement: Pen path command popovers
The Pen and Freeform Pen SHALL provide separate operation, alignment and stacking menus. Commands SHALL reflect the available target and selection.

#### Scenario: Path command menus
- **WHEN** the user opens each drawing tool command menu
- **THEN** operation, alignment, and stacking choices are grouped separately and commands needing components show appropriate availability

#### Scenario: Arrange selected components
- **WHEN** the user distributes gaps or changes the stack order of selected path components
- **THEN** the geometry spacing or component order changes and the edit is undoable

### Requirement: Pen path display popover
The Pen SHALL expose path thickness, color, and Rubber Band in its path settings popover.

#### Scenario: Path display settings
- **WHEN** the user changes thickness or toggles Rubber Band
- **THEN** the Pen options and sample line reflect the new values
