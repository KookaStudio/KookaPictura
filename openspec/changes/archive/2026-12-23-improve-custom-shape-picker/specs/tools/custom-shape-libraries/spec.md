## ADDED Requirements

### Requirement: Browse custom shapes in the options bar

The Custom Shape options bar SHALL expose an active shape thumbnail and a dropdown with collapsible groups of existing presets, a resizable picker, and a gear menu.

#### Scenario: Browse and resize the shape picker
- **WHEN** the picker is opened, a preset group is collapsed or expanded, and the resize grip is dragged
- **THEN** the picker SHALL show or hide that group's presets and change the visible browsing area without changing the active shape

#### Scenario: Change shape presentation
- **WHEN** Text Only, Small Thumbnail, Large Thumbnail, Small List, or Large List is selected
- **THEN** the picker SHALL use the specified names and icon treatment while keeping the active shape and its geometry

### Requirement: Manage custom shapes from the picker

The picker SHALL expose Rename Shape, Delete Shape, Append Default Shapes, Import Shapes, and Export Selected Shapes. It SHALL retain the existing replacement, reset, whole-set save, and Preset Manager operations.

#### Scenario: Rename or delete a selected shape
- **WHEN** the user renames or deletes the selected preset
- **THEN** the shared store SHALL reflect the edit, retaining the active shape and Defined Size after rename and choosing an available fallback after deletion

#### Scenario: Append, import, and export shapes
- **WHEN** the user appends default shapes, imports a supported set, or exports selected shapes
- **THEN** append and import SHALL preserve existing rows, and export SHALL contain only the selected rows in the native format
