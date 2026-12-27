# tools/type-outline Specification Delta

## MODIFIED Requirements

### Requirement: Create Work Path traces a type layer

`Type > Create Work Path` SHALL trace the current type layer's glyph outlines in document pixels into the document's single work path, leave the type layer unchanged, make the work path the active Paths-panel row, and record exactly one `Create Work Path` state. A new work path SHALL replace the previous work path. The command SHALL be disabled for a non-type layer, a face without outline data, a document whose type layers cannot be re-set, or an open Type tool session, and SHALL record no state when it does not apply. The outline of a layer with several character styles SHALL follow every run.

#### Scenario: The path follows the rendered type [tout_path_bounds]

- **WHEN** `Type > Create Work Path` runs on an engine-authored, single-run point-type layer
- **THEN** the work path's outline lies within one pixel of the rendered glyphs, the path is the active Paths-panel row, and the type layer's content and history are otherwise unchanged

#### Scenario: A new work path replaces the old one [tout_path_replaces]

- **WHEN** the document already has an unsaved work path and `Type > Create Work Path` runs on a type layer
- **THEN** the new path replaces the old work path, one undo restores the old path, and the type layer is unchanged

#### Scenario: Outline-less fonts are refused [tout_path_no_outlines]

- **WHEN** the current type layer's face has no outline data
- **THEN** `Create Work Path` is disabled and records no history state

### Requirement: Outline commands cover the type placements

Create Work Path and Convert to Shape SHALL use the visible outlines of warped type, the rotated glyphs of type on a path, and the laid-out glyphs of area type. Area type SHALL trace its laid-out glyphs without the render-time clip to the area path, which is the documented approximation. Horizontal point and paragraph type SHALL trace each character run in its own style. Convert to Shape SHALL fill a layer of several colours with its first run's colour, since a shape layer holds one fill.

#### Scenario: Warped type traces its warped outline [tout_warped]

- **WHEN** a warped type layer is converted to a work path or a shape
- **THEN** the outline follows the warped glyphs rather than the unwarped layout

#### Scenario: On-path type traces its placed glyphs [tout_onpath]

- **WHEN** a type-on-a-path layer is converted to a work path or a shape
- **THEN** each glyph outline sits where the type renders along the path, rotated with the path tangent

#### Scenario: Area type traces its laid-out glyphs [tout_area]

- **WHEN** an area-type layer is converted
- **THEN** the outline covers the glyphs as laid out in the area box, without clipping them to the area path
