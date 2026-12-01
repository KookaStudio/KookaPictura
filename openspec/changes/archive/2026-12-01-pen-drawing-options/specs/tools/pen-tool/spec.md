## ADDED Requirements

### Requirement: Pen drawing Options bar follows the output and target

Pen and Freeform Pen SHALL present the existing Shape, Path, and Pixels modes. Shape mode SHALL provide functional fill and stroke appearance for publishing a shape and for a single eligible shape layer. Linked width and height SHALL edit an existing eligible shape. Path and Pixels SHALL retain their geometry and brush behavior, respectively. Geometry-only targets SHALL NOT receive shape appearance. Shape publication SHALL be one creation edit including appearance and applicable straight-edge snapping. Failed publication SHALL preserve the pre-publication Work Path, layer stack, document resources, active target, history and redo. Freeform Shape SHALL stage its geometry without an intermediate history entry; Pen SHALL retain its existing anchor and close-path history, and Pixels and Path landing SHALL retain their existing behavior. Pen and Freeform Pen SHALL retain their tool-specific gesture options.

#### Scenario: Draw and then edit a Pen shape [pen_draw_shape_options]

- **WHEN** a user configures appearance and straight-edge snapping in Pen Shape mode, draws a closed contour, and changes appearance and linked bounds on the selected shape
- **THEN** the shape uses the configured appearance and snapped geometry on creation, and the layer property changes are undoable

#### Scenario: Draw a Freeform Pen shape then change output mode [freeform_draw_shape_options]

- **WHEN** a user configures Freeform Pen appearance, draws a shape, and changes to Path or Pixels
- **THEN** the new shape has the configured style, the other modes keep their existing outputs, and shape appearance controls are unavailable for geometry-only or raster outputs

#### Scenario: Reject invalid pattern publication [pen_publish_failure]

- **WHEN** a Pen or Freeform Shape publication cannot load its configured fill or stroke pattern
- **THEN** no partial layer or resource is retained, the pre-publication Work Path and active target remain, and history and redo are unchanged

#### Scenario: Publish a styled Magnetic shape [magnetic_shape_options]

- **WHEN** a user configures appearance and straight-edge snapping and completes a Magnetic Pen Shape trace
- **THEN** the resulting layer has that appearance and snapped geometry in one undoable and redoable publication, while explicit saved and vector-mask rows remain geometry targets

### Requirement: Pen gives access to component commands

When a completed path or shape target is available, the Pen drawing Options pages SHALL offer access to Merge Shape Components and to the selection tool for component alignment and distribution. The handoff SHALL retain the intended geometry target and SHALL be unavailable while a pointer gesture, open Pen subpath, active Magnetic trace or conflicting live session exists. The document and exact target SHALL be captured before Pen deactivation and revalidated after the tool switch; a changed document or target SHALL prevent command dispatch.

#### Scenario: Hand completed geometry to Path Selection [pen_component_handoff]

- **WHEN** a user invokes the Pen toolbar component commands while targeting completed geometry
- **THEN** the selected path or shape reaches Path Selection, Merge uses its existing admission and undo, and alignment and distribution operate on components selected there

#### Scenario: Refuse an unfinished or retargeted handoff [pen_handoff_idle]

- **WHEN** a pointer gesture, open Pen subpath, Magnetic trace or conflicting session is active, or the document or exact target changes during tool switching
- **THEN** the component command does not dispatch against a different target and existing geometry and history are preserved
