## ADDED Requirements

### Requirement: Pen shape booleans commit eligible targets and empty results

Pen shape booleans SHALL recheck the active shape's write eligibility at
commit. Refused publication SHALL preserve the target and pre-publication Work
Path. A valid empty result SHALL replace its target geometry in one undoable
Path Operation and render no shape after PSD save and reopen. A subsequent
Combine on that empty shape SHALL be able to populate its outline.

#### Scenario: Refuse a protected shape [pen_protected_shape_boolean]

- **WHEN** a Pen shape boolean targets a position-locked or fully locked shape
- **THEN** the shape geometry, layer count and closed Work Path are preserved
  without a Path Operation history entry

#### Scenario: Commit an empty shape [pen_empty_shape_boolean]

- **WHEN** a Pen shape boolean intersects disjoint contours or subtracts a
  contour covering the target
- **THEN** it commits once, clears the staged Work Path and leaves a shape
  with no rendered pixels that supports undo, redo, save and reopen, and Combine

#### Scenario: Preserve legacy permissive masks [pen_legacy_empty_mask]

- **WHEN** the vector mask decoder reads an empty mask with no initial-fill record
- **THEN** the renderer keeps the existing permissive coverage
