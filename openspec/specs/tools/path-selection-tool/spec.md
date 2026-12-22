# tools/path-selection-tool Specification

## Purpose
The Path Selection tool: select and move whole paths and path components.

## Requirements

### Requirement: Path Selection tool

Clicking a Work Path component (its outline, a lone anchor, or the inside of a
closed one) SHALL select it whole, drawing its anchors solid, without recording
history; clicking empty canvas SHALL clear the selection. Dragging a component
SHALL move it, handles included, and record exactly one "Drag Path" state;
Alt-dragging SHALL leave it in place and move a copy, recording one "Duplicate
Path Component" state. Delete or Backspace SHALL remove a selected component as
one "Delete Path" state. Show Bounding Box SHALL frame the selected component's
curve.

#### Scenario: Select, move, copy, and delete a component

- **WHEN** the `tst_path_selection_tools` test clicks inside a closed square beside an open line, drags it, toggles Show Bounding Box, Alt-drags it, and presses Delete
- **THEN** the click records nothing, the drag records one "Drag Path" state moving only the square, the bounding box frames its curve, the Alt-drag adds a moved copy as one "Duplicate Path Component" state, and Delete removes the copy as one "Delete Path" state

### Requirement: Select path components and anchors

Path Selection and Direct Selection SHALL support Shift-click toggling and marquee selection of multiple components or anchors respectively, including across components of the active Work, saved, or editable shape/vector-mask path. An ordinary click SHALL replace the relevant selection. Clicking empty canvas, switching tools, changing the path target, or invalidating selection through document changes SHALL clear it. Selected components and anchors SHALL be visually distinguishable. Selection alone SHALL NOT edit geometry or add history.

#### Scenario: Toggle and replace selection [pt_select]

- **WHEN** components or anchors in different components are selected by Shift-click and then an ordinary click selects another
- **THEN** Shift-click toggles the hit item, the ordinary click replaces the selection, and geometry and history remain unchanged

#### Scenario: Marquee selection [pt_marquee]

- **WHEN** a marquee encloses items in multiple components of the active path
- **THEN** the enclosed components or anchors are selected and visibly distinguished without changing geometry or history

#### Scenario: Clear and invalidate selection [pt_clear]

- **WHEN** multiple items are selected and the user clicks empty canvas, switches tools, changes the target, or a document change invalidates the selection
- **THEN** selection clears without adding history, including when the replacement target has matching indices

### Requirement: Merge Shape Components

Path Selection SHALL expose Merge Shape Components in its Path Operations menu. The command SHALL normalize overlapping components of the active editable path as one undoable edit. It SHALL compare the effective input and output fills on a shared i64 overlay grid and decline when component or hole counts, edge contacts, or bidirectionally certified boundary displacement differ beyond 1/256 document pixel. Overlay quantization and floating-point predicates limit detection of sub-grid topology changes. Work and saved paths SHALL use the 0.1-pixel adaptive flattening and recursion cap used by path coverage; layer vector masks SHALL use the renderer's closed polylines. It SHALL preserve independent contours and other document paths. An explicitly selected Paths row SHALL take priority over shape-layer fallback. It SHALL use the target's effective fill rule and preserve layer styling and mask flags. Unavailable, unchanged, or unsupported input SHALL leave document geometry and history, including redo, intact.

#### Scenario: Merge overlapping active Work Path contours [merge_work]

- **WHEN** a Work Path contains overlapping additive contours, an existing hole, and an independent curve, and the user chooses Merge Shape Components
- **THEN** the overlap is resolved into one outer contour, the hole and independent curve remain, and one Undo restores the original contours

#### Scenario: Merge nested overlapping contours [merge_nested]

- **WHEN** overlapping contours are enclosed by another contour that contributes to the target's winding or parity
- **THEN** the result preserves the original filled and unfilled regions, including the overlap, within the stated boundary tolerance

#### Scenario: Merge a saved path or a layer vector outline [merge_target]

- **WHEN** the user merges a selected saved path while a shape layer is selected, and then merges an eligible layer vector outline
- **THEN** each merge only changes its own target, the layer uses its own fill rule, and style and mask flags are retained

#### Scenario: Merge a curved layer mask [merge_curved_mask]

- **WHEN** overlapping curved contours in an eligible layer vector mask are merged
- **THEN** the result preserves the renderer's effective filled region within the stated boundary tolerance and retains any open mask contours unchanged

#### Scenario: Merge with a focused contour [merge_focus]

- **WHEN** one contour of the active path has focus and the path contains another overlapping group
- **THEN** the command merges the whole active path, including that other group, without changing another path

#### Scenario: No geometry to merge [merge_noop]

- **WHEN** the user has no editable target or tries to merge unchanged or unsupported geometry
- **THEN** no new history state or geometry change is produced and any redo branch remains available

#### Scenario: Decline an unsafe layer mask rewrite [merge_mask_declined]

- **WHEN** an imported mask has stored operations that cannot safely survive a rewrite, or normalization would remove its last filled contour and make the mask permissive
- **THEN** the mask bytes, effective fill and history, including any redo branch, remain unchanged

### Requirement: Resolve canvas path targets

Path Selection SHALL hit-test closed component interiors, outlines and lone anchors. An outline or anchor hit SHALL win over an interior-only hit within a path, with the topmost component taking precedence within each hit class. Its layer scope SHALL consider selected layers or all eligible visible layers in topmost order. Explicit Work or saved path selection SHALL remain usable and SHALL be released by an explicit Layers UI action that changes the layer anchor; changes to only the selected set and history restoration SHALL retain their existing routing. Before changing that anchor, an active path gesture or path-transform preview SHALL be cancelled and restored on its captured target, including the original mask bytes and live shape metadata, without adding history. The tool SHALL preserve within-path Shift selection and support Shift extension of layer selection. With the layer path target active, the LayerTarget anchor SHALL identify the one focused shape path for editing, Merge and contextual transforms even when several layers are selected. A focus change SHALL invalidate the previous path selection. Hidden or locked layer outlines SHALL be skipped. Raster layer vector masks SHALL be edited via explicit Paths selection. Path Selection SHALL decline edits that would discard unsupported imported vector-mask records.

#### Scenario: Change between geometry and shape layers [scope_target]

- **WHEN** a user picks a Work or saved path, then selects different shape layers and clicks their interiors in Active Layers or All Layers scope
- **THEN** the paths remain editable when explicitly reselected, the hit targets the expected layer and topmost component, and Shift preserves the layer set while editing, Merge and contextual transforms target only the focused path

#### Scenario: Respect layer and mask eligibility [scope_eligible]

- **WHEN** a user clicks overlapping hidden, locked and visible shape layers, including shapes in nested groups with hidden ancestors, or explicitly selects a raster layer vector mask
- **THEN** layer picking skips the hidden and locked outlines, and the mask is editable only while its row is active

### Requirement: Path Selection Options controls

The options bar SHALL reuse editable shape appearance and linked dimensions for a focused eligible shape layer. It SHALL make these controls unavailable for geometry-only paths and non-shape masks. The options bar SHALL provide the full Path Operations menu (New Layer, Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping Shapes, a separator, and Merge Shape Components), within-path component alignment and distribution, straight-edge pixel snapping on eligible shapes, and non-document overlay display settings. The shared operation choice SHALL be reflected in its check state, and Merge Shape Components SHALL be enabled only when an editable target with at least two components is applicable. Both path-selection tool options pages SHALL expose shared layer scope and a shared Constrain Path Dragging checkbox that defaults off. Direct Selection SHALL use it to expose a constrained segment drag that keeps neighboring geometry fixed. Edge snapping SHALL move each snapped anchor’s handles by the same delta as the anchor.

#### Scenario: Path Operations menu state [path_operations_menu]

- **WHEN** Path Selection is active without a path and then with an editable two-component Work Path
- **THEN** its Path Operations menu lists New Layer (checked), Combine Shapes, Subtract Front Shape, Intersect Shape Areas, Exclude Overlapping Shapes, a separator, and Merge Shape Components; selecting an operation updates the checked item, and Merge is disabled without a two-component target and enabled with one

#### Scenario: Edit the shape layer from Path Selection [path_shape_options]

- **WHEN** an eligible shape is the path target
- **THEN** the appearance and size controls edit the shape with undo, and switching to a geometry-only path makes them unavailable

#### Scenario: Arrange selected components and control the overlay [path_arrange]

- **WHEN** a user selects components in a single path and chooses alignment or distribution, or changes their path display options
- **THEN** the geometry operations respect the component bounds and make one undo entry each, and overlay settings do not add history

#### Scenario: Snap straight edges and constrain a segment drag [path_edge_drag]

- **WHEN** a user aligns the edges of a shape or drags a segment with Direct Selection and Constrain Path Dragging enabled
- **THEN** straight shape edges snap to pixels, snapped anchors and their handles move together, and the constrained drag changes only the hit segment's handles

#### Scenario: Use the Path Selection controls on a graphical desktop [path_options_desktop]

- **WHEN** the user opens an RGB document with two shape layers and a separate Work Path on an XCB or Wayland desktop, then switches between Path Selection and Direct Selection
- **THEN** the Options bar SHALL expose the controls for the current target, show a readable path overlay, and keep the shared scope and drag setting in sync

### Requirement: Display selected shape layer outlines

When the layer path is the target, the canvas SHALL display the outlines of all selected visible shape layers. Path Selection and Direct Selection SHALL expose editable handles only for the focused path. An explicit Paths panel row SHALL suppress the shape-layer outlines. Turning off Target Path SHALL hide passive shape outlines while the focused editing overlay retains its curve, anchors and handles. Extras SHALL hide both overlays when Target Path is a member of Extras.

#### Scenario: Highlight several selected shape layers [path_selected_layer_outlines]

- **WHEN** a user selects two visible shape layers and switches between a drawing-independent tool and the path selection tools
- **THEN** both outlines SHALL be visible without editing either layer or recording history, and explicit path selection SHALL show the explicit path instead

#### Scenario: Control selected shape outlines [selected_shape_layer_passive_visibility]

- **WHEN** a user turns off Target Path in Move or Direct Selection with several shape layers selected
- **THEN** the passive outlines SHALL disappear and the focused Direct Selection overlay SHALL stay visible until Extras is turned off

### Requirement: Apply overlap operations to existing path components

Path Selection SHALL apply Combine, Subtract Front, Intersect, and Exclude to selected closed components of one editable path when that path has a base contour. Other closed components form the base, or the backmost closed contour forms the base when all are selected. Apply the operation to each selected contour above the base in path order. Open contours SHALL be retained. The committed polygon approximation SHALL use the target fill rule and create at most one undoable edit. When no eligible components are selected, the choice SHALL remain a drawing preference. The New Layer action SHALL select the drawing preference. Merge Shape Components SHALL retain its separate behavior.

#### Scenario: Apply each menu operation to a focused path [path_existing_boolean]

- **WHEN** a user selects the front component of two overlapping contours and chooses one of the four Path Operations
- **THEN** the focused path SHALL show the corresponding filled area, unaffected paths SHALL remain unchanged, and Undo SHALL restore the original contours

#### Scenario: Retain an empty Boolean result [path_existing_boolean_empty]

- **WHEN** a user intersects disjoint closed contours in a shape layer
- **THEN** the layer SHALL keep its style with an empty outline and Undo SHALL restore its original fill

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
