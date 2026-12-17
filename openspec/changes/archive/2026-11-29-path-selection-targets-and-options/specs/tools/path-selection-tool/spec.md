## ADDED Requirements

### Requirement: Resolve canvas path targets

Path Selection SHALL hit-test closed component interiors, outlines and lone anchors. An outline or anchor hit SHALL win over an interior-only hit within a path, with the topmost component taking precedence within each hit class. Its layer scope SHALL consider selected layers or all eligible visible layers in topmost order. Explicit Work or saved path selection SHALL remain usable and SHALL be released by an explicit Layers UI action that changes the layer anchor; changes to only the selected set and history restoration SHALL retain their existing routing. Before changing that anchor, an active path gesture or path-transform preview SHALL be cancelled and restored on its captured target, including the original mask bytes and live shape metadata, without adding history. The tool SHALL preserve within-path Shift selection and support Shift extension of layer selection. With the layer path target active, the LayerTarget anchor SHALL identify the one focused shape path for editing, Merge and contextual transforms even when several layers are selected. A focus change SHALL invalidate the previous path selection. Hidden or locked layer outlines SHALL be skipped. Raster layer vector masks SHALL be edited via explicit Paths selection. Path Selection SHALL decline edits that would discard unsupported imported vector-mask records.

#### Scenario: Change between geometry and shape layers [scope_target]

- **WHEN** a user picks a Work or saved path, then selects different shape layers and clicks their interiors in Active Layers or All Layers scope
- **THEN** the paths remain editable when explicitly reselected, the hit targets the expected layer and topmost component, and Shift preserves the layer set while editing, Merge and contextual transforms target only the focused path

#### Scenario: Respect layer and mask eligibility [scope_eligible]

- **WHEN** a user clicks overlapping hidden, locked and visible shape layers, including shapes in nested groups with hidden ancestors, or explicitly selects a raster layer vector mask
- **THEN** layer picking skips the hidden and locked outlines, and the mask is editable only while its row is active

### Requirement: Path Selection Options controls

The options bar SHALL reuse editable shape appearance and linked dimensions for a focused eligible shape layer. It SHALL make these controls unavailable for geometry-only paths and non-shape masks. The options bar SHALL provide Merge Shape Components, within-path component alignment and distribution, straight-edge pixel snapping on eligible shapes, and non-document overlay display settings. Both path-selection tool options pages SHALL expose shared layer scope and a shared Constrain Path Dragging checkbox that defaults off. Direct Selection SHALL use it to expose a constrained segment drag that keeps neighboring geometry fixed. Edge snapping SHALL move each snapped anchor’s handles by the same delta as the anchor.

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
