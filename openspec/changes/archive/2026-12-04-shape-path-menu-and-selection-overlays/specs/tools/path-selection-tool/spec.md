## ADDED Requirements

### Requirement: Icon-led Path Operations menus

The Path Selection, Pen, and Freeform Pen Path Operations menus SHALL show the same five drawing operation rows and icons as the Shape tools, followed by a separated Merge Shape Components row with an icon. Command availability SHALL follow what each tool supports and whether there is an eligible merge target.

#### Scenario: Path Selection operation menu [path_selection_operation_icons]

- **WHEN** a user opens the Path Selection operation menu
- **THEN** the five drawing rows appear in order with icons, followed by a separated Merge Shape Components row with its own icon and existing target-dependent availability

#### Scenario: Pen operation menus [pen_operation_icons]

- **WHEN** a user opens the Pen or Freeform Pen operation menu
- **THEN** the five drawing rows appear in order with distinct icons and the current operation indicated, followed by a separated Merge Shape Components row with its own icon

### Requirement: Show selected shape outlines

In layer-target mode, Path Selection and Direct Selection SHALL display the outlines and hollow anchors of the other selected visible, editable shape layers alongside the focused path. The focused path SHALL retain its component and anchor selection cues. An explicit Paths target SHALL show its own overlay. Layer selection changes SHALL update the overlay without adding history.

#### Scenario: Multiple selected shape outlines [selected_shape_overlays]

- **WHEN** a user selects two eligible shape layers, focuses one component, switches between the path selection tools, then reduces the selection to one layer
- **THEN** both shapes' outlines and anchors appear while selected, only the focused component receives selection cues, and the dropped shape's overlay disappears without a history state

#### Scenario: Explicit path and shape eligibility [shape_overlay_eligibility]

- **WHEN** a saved Paths row is active while several shape layers are selected, or a secondary selected shape is hidden or locked
- **THEN** the saved path displays alone while it is active, and hidden or locked secondary shapes contribute no layer-target overlay
