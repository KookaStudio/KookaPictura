## ADDED Requirements

### Requirement: Display selected shape layer outlines

When the layer path is the target, the canvas SHALL display the outlines of all selected visible shape layers. Path Selection and Direct Selection SHALL expose editable handles only for the focused path. Explicit Paths panel rows and the Target Path visibility control SHALL take precedence.

#### Scenario: Highlight several selected shape layers [path_selected_layer_outlines]

- **WHEN** a user selects two visible shape layers and switches between a drawing-independent tool and the path selection tools
- **THEN** both outlines SHALL be visible without editing either layer or recording history, and explicit path selection SHALL show the explicit path instead

### Requirement: Apply overlap operations to existing path components

Path Selection SHALL apply Combine, Subtract Front, Intersect, and Exclude to selected closed components of one editable path when that path has a base contour. Other closed components form the base, or the backmost closed contour forms the base when all are selected. Apply the operation to each selected contour above the base in path order. Open contours SHALL be retained. The committed polygon approximation SHALL use the target fill rule and create at most one undoable edit. When no eligible components are selected, the choice SHALL remain a drawing preference. The New Layer action SHALL select the drawing preference. Merge Shape Components SHALL retain its separate behavior.

#### Scenario: Apply each menu operation to a focused path [path_existing_boolean]

- **WHEN** a user selects the front component of two overlapping contours and chooses one of the four Path Operations
- **THEN** the focused path SHALL show the corresponding filled area, unaffected paths SHALL remain unchanged, and Undo SHALL restore the original contours

#### Scenario: Retain an empty Boolean result [path_existing_boolean_empty]

- **WHEN** a user intersects disjoint closed contours in a shape layer
- **THEN** the layer SHALL keep its style with an empty outline and Undo SHALL restore its original fill
