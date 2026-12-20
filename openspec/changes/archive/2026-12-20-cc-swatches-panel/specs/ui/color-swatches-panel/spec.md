## ADDED Requirements

### Requirement: Grouped Swatches library
The Swatches panel SHALL organize colors into collapsible built-in and user-created groups while keeping old flat libraries readable.

#### Scenario: Organize a saved collection
- **WHEN** a user opens a built-in group or creates and edits a user group
- **THEN** its colors are visible when expanded, and the saved hierarchy and colors survive reopening

#### Scenario: Open a flat collection
- **WHEN** a previously saved flat swatch set opens
- **THEN** its original colors and order remain available at the root

### Requirement: Swatches panel discovery and selection
The panel SHALL support name search, separate recent colors, and selection independent of the current foreground color.

#### Scenario: Filter and display colors
- **WHEN** the user searches for a color or group and changes display options
- **THEN** matching colors and their group path remain visible, and the user can independently hide search and recents

#### Scenario: Move a selection
- **WHEN** the user drags selected swatches or a group to a destination in the panel
- **THEN** the library saves their new order and membership without creating duplicate colors

### Requirement: Swatches library commands
The panel SHALL allow appending default and legacy palettes and exporting a selection while retaining the color records supported by each file format.

#### Scenario: Export a chosen library subset
- **WHEN** a selection of groups or swatches is saved
- **THEN** only the selected colors are exported, with group structure retained in ASE

#### Scenario: Validate group blocks during interchange
- **WHEN** an ASE file contains valid nested group blocks or malformed group boundaries
- **THEN** valid groups round-trip and malformed group boundaries are rejected

### Requirement: Create a named swatch preset
The Swatches panel SHALL prompt for a name when the user chooses the footer, menu, or context-menu New Swatch Preset command. Alt-click on the footer command SHALL save using a generated name without prompting.

#### Scenario: Name a new swatch preset [sw_cc_new_name]
- **WHEN** the user names a new swatch preset and accepts the prompt
- **THEN** the panel saves the foreground color under that name in the selected group or library root

#### Scenario: Bypass the new swatch name prompt [sw_cc_new_alt]
- **WHEN** the user Alt-clicks the New Swatch footer button
- **THEN** the foreground color is saved under a generated name without opening the prompt

### Requirement: Apply a swatch to the active document
An ordinary swatch click SHALL set the foreground color and recolor selected document content that exposes an editable solid color.

#### Scenario: Apply a swatch to selected layer content [sw_cc_apply]
- **WHEN** a color is clicked while a solid-color layer is selected
- **THEN** the panel updates both the foreground color and the selected layer's color

#### Scenario: Drop a swatch onto a bitmap layer [sw_cc_layer_drop]
- **WHEN** a color is dropped onto a bitmap layer in the Layers panel or onto its visible pixels in the canvas
- **THEN** a solid color fill layer clips to that bitmap layer

## MODIFIED Requirements

### Requirement: Existing default palette preserved

The Swatches panel SHALL make the colors of the earlier fixed grid available
through its Legacy Swatches command. A fresh application profile SHALL present
the grouped default palette.

#### Scenario: Default palette matches [sw_default_palette]

- **WHEN** a user appends Legacy Swatches to a fresh profile
- **THEN** the library contains a Legacy Swatches group with the forty-eight colors of the earlier palette
