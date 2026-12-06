## MODIFIED Requirements

### Requirement: Skew, Distort, and Perspective transform gestures

The Free Transform session SHALL expose a mode of `Free` (the existing
similarity), `Skew`, `Distort`, or `Perspective`. In `Free` the existing scalars
drive the transform; in a projective mode the session SHALL hold the live target
quad and the scalars SHALL be unused. A corner drag in `Distort` SHALL move that
corner by the press-to-pointer delta, preserving the grab offset, and SHALL stop
where the quad would become concave or fold over itself. A `Distort` corner drag
SHALL carry the reference point with the quad, keeping its position within the
box. While View > Snap and Snap To > Guides are on and document guides are
shown, a `Distort` corner SHALL snap to a vertical guide and/or a horizontal
guide within 8 screen pixels of its proposed position, and the snapped position
SHALL be the one committed. `Distort` SHALL
be refused for an editable type layer unless the session targets pixels lifted
by a selection. A corner drag in `Perspective` SHALL project the press-to-pointer
delta onto the press-time directions of the corner's two edges, pick the edge
with the larger projection, and move the corner along that edge by the
projection while the edge's other corner moves by the same amount in the
opposite direction, so the edge's midpoint stays fixed. The edge SHALL be
re-picked on every move of the same drag. The two corners MAY meet and pass
through each other, turning the box into a triangle and then a bowtie. An edge
drag in `Perspective` SHALL slide that edge's two endpoints along the edge's own
axis, leaving the opposite edge fixed. A `Perspective` drag SHALL carry the
reference point, keeping its bilinear position within the box. `Perspective`
SHALL be refused for an editable type layer unless the session targets pixels
lifted by a selection.
In `Skew`, a corner drag SHALL move that corner alone along whichever of its two
adjacent edges the drag follows most, and an edge drag SHALL slide that edge's
two endpoints only along the edge's own axis. Holding Alt in `Skew` SHALL move
the opposite corner, or the opposite edge, by the same displacement in the
opposite direction; Shift SHALL have no effect in `Skew`. A `Skew` corner drag on
an editable type layer SHALL slide the whole followed edge, keeping the quad a
parallelogram so the text stays type. A `Skew` corner drag SHALL stop where the
quad would become concave or fold over itself. A `Distort` or `Skew` gesture
that would make the quad degenerate SHALL be clamped to the last convex quad, or
refused when no finite convex result exists. A `Perspective` gesture that would
make the quad degenerate (a non-finite corner, under 1 px² of area, or three
consecutive corners on one line) SHALL be refused, keeping the last quad. Hit testing in a projective mode
SHALL accept only the eight bounding handles; a press away from a handle SHALL
not move or rotate. Committing SHALL call `transform_layer_quad` for the
projective modes and `transform_layer` for `Free`, recomposite, and record
exactly one `"Free Transform"` history state; an identity commit SHALL record
none; Escape SHALL leave the document bit-identical with no history state added.
The precise gesture semantics are inferred from Photoshop's Distort, Skew, and
Perspective modes (a CS6 screen recording, no reference image oracle); the
projective map itself is exact.

#### Scenario: Distort commits the dragged corner

- **WHEN** a `Distort` session drags one corner and commits
- **THEN** the layer's source corner is at its press-time position plus the pointer delta and exactly one `"Free Transform"` state is added

#### Scenario: A Distort corner keeps the grab offset [distort_grab_offset]

- **WHEN** a `Distort` corner is grabbed a few pixels away from its exact handle position and dragged
- **THEN** the corner moves by the pointer delta and does not jump to the pointer

#### Scenario: A Distort corner stops before folding [distort_convex]

- **WHEN** a `Distort` session drags a corner past the point where the quad would become concave
- **THEN** the stored quad stays convex and the dragged corner has not crossed to the other side

#### Scenario: A Distort corner carries the reference point [distort_pivot]

- **WHEN** a `Distort` session drags a corner
- **THEN** the reference point keeps the same position within the moving box

#### Scenario: A Distort corner snaps to a visible guide [distort_guide_snap]

- **WHEN** a `Distort` corner is dragged within 8 screen pixels of a visible document guide
- **THEN** the corner lands on the guide and the committed quad uses that position

#### Scenario: A Distort corner ignores guides with Snap off [distort_guide_snap_off]

- **WHEN** View > Snap is off and a `Distort` corner is dragged within 8 screen pixels of a visible document guide
- **THEN** the corner lands at its proposed position

#### Scenario: Distort is refused on editable type [distort_type]

- **WHEN** `Distort` is begun on an editable type layer without a selection that lifts its pixels
- **THEN** no session begins and the document is unchanged

#### Scenario: A Perspective corner spreads its edge symmetrically [perspective_corner]

- **WHEN** a `Perspective` session drags the top-right corner of an unrotated box mostly to the right and commits
- **THEN** the top-right corner moves right by the horizontal delta, the top-left corner moves left by the same amount, the bottom corners stay put, and exactly one `"Free Transform"` state is added

#### Scenario: A Perspective drag re-picks its edge [perspective_switch]

- **WHEN** a `Perspective` corner drag first moves mostly sideways and then, in the same drag, mostly vertically
- **THEN** the quad first spreads the corner's horizontal edge and then instead spreads its vertical edge, with the horizontal edge back at its press-time position

#### Scenario: A tilted edge spreads along itself [perspective_tilted]

- **WHEN** a `Perspective` corner drag starts from a box whose edge is no longer axis-aligned
- **THEN** both corners of the picked edge move along that edge's press-time line, about its midpoint

#### Scenario: Perspective corners may cross into a bowtie [perspective_bowtie]

- **WHEN** a `Perspective` corner is dragged past its edge partner
- **THEN** the two corners have swapped sides of the edge's midpoint and the session keeps the crossed quad

#### Scenario: A Perspective edge handle slides only its edge [perspective_edge]

- **WHEN** a `Perspective` session drags the top edge handle diagonally
- **THEN** the top corners move only along the top edge's axis and the bottom corners stay put

#### Scenario: A Perspective drag carries the reference point [perspective_pivot]

- **WHEN** a `Perspective` session with the reference point at the box centre drags a corner
- **THEN** the reference point equals the average of the new quad's corners

#### Scenario: Perspective is refused on editable type [perspective_type]

- **WHEN** `Perspective` is begun on an editable type layer without a selection that lifts its pixels
- **THEN** no session begins and the document is unchanged

#### Scenario: A Skew corner follows its dominant edge [skew_corner]

- **WHEN** a `Skew` session drags a corner mostly along one of its two adjacent edges
- **THEN** only that corner moves, along that edge, and the other corners stay put

#### Scenario: Skew slides one edge

- **WHEN** a `Skew` session drags an edge handle with an off-axis component
- **THEN** the edge's two endpoints move only along the edge's axis and the opposite edge is unchanged

#### Scenario: Alt mirrors the opposite corner or edge [skew_alt]

- **WHEN** a `Skew` session drags a corner or edge with Alt held
- **THEN** the opposite corner or edge moves by the same displacement in the opposite direction

#### Scenario: Skew keeps editable type a parallelogram [skew_type]

- **WHEN** a `Skew` session on an editable type layer drags a corner
- **THEN** the corner's whole followed edge slides and the quad remains a parallelogram

#### Scenario: A Skew corner stops before folding [skew_convex]

- **WHEN** a `Skew` session drags a corner past the point where the quad would become concave
- **THEN** the stored quad stays convex and the dragged corner has not crossed to the other side

#### Scenario: Escape cancels a projective mode exactly

- **WHEN** a projective-mode session is begun, a gesture is applied, and Escape is pressed
- **THEN** the document equals its pre-session value and the history count is unchanged

#### Scenario: A degenerate drag is refused

- **WHEN** a projective gesture would place three corners on one line
- **THEN** the session's quad is not collapsed to a degenerate shape
