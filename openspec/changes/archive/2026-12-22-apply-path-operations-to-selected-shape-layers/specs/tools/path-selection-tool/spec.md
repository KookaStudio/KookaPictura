## ADDED Requirements

### Requirement: Apply area operations to selected shape layers

When no Paths row or existing component is selected, the Path Selection
options bar SHALL apply Combine, Subtract Front, Intersect, or Exclude to two
or more visible, editable shape layers in one container with compatible
geometry. Subtract Front SHALL remove the higher operands from the backmost
selected shape. The result SHALL retain the topmost selected layer's
appearance and stack position. Unselected layers SHALL remain. The
transaction SHALL be undoable and redoable with its corresponding layer
selection. Unsupported multi-layer selections SHALL disable the four
operations. Existing explicit Paths targets and focused component selections
SHALL take priority over the layer selection.

#### Scenario: Apply a shape-layer area operation [selected_shape_layer_boolean]

- **WHEN** the user selects distinct shape rows and invokes an area operation
  in the Path Selection options bar
- **THEN** the selected shapes become one editable shape in the topmost
  selected position with the expected fill and no change to unrelated layers,
  with selection and geometry restored by undo and redo

#### Scenario: Refuse incompatible selected layers [selected_shape_layer_refusal]

- **WHEN** the user selects a shape and a raster or locked shape layer with no
  explicit path target
- **THEN** the area operations are unavailable and the document stays intact

#### Scenario: Keep explicit path targets [selected_shape_layer_explicit_path]

- **WHEN** multiple shape layers are selected and a Work Path with selected
  components is the explicit target
- **THEN** the area operation applies to the Work Path and leaves the layer
  stack intact
