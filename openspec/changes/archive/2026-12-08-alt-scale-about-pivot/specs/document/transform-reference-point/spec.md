## MODIFIED Requirements

### Requirement: Pivot-anchored gestures and numeric setters

The rotate gesture SHALL rotate about the reference point's current document
position. The numeric setters SHALL be absolute. Except for X/Y, they SHALL
keep the reference point's current document position fixed while changing the
transform:

- X/Y SHALL move the reference point only: in absolute mode the value is the
  document position, in relative mode it is the offset from the session origin;
  the rendered image MUST NOT move and the marker MUST land on the requested
  position.
- W/H SHALL set the horizontal/vertical scale as a percentage of the source
  rect (100 = unchanged), scaling about the reference point; a link flag SHALL
  apply the changed axis's factor to both axes.
- The rotation angle SHALL set the clockwise rotation in degrees about the
  reference point.
- H/V SHALL set the horizontal/vertical skew in degrees, shearing about the
  reference point; the shear SHALL be committed through the projective
  (affine quad) op.

Handle drags in `Free` SHALL keep the opposite-handle anchor, except with Alt
held. With Alt held, a scale-handle drag in `Free` or `Scale` SHALL keep the
reference point's document position fixed instead: a corner handle SHALL scale
about it on both axes, and a side handle SHALL scale about it on that handle's
axis only, leaving the other axis unchanged. Shift with Alt SHALL still lock a
corner's aspect ratio. The anchor SHALL follow the Alt key throughout the drag:
pressing or releasing Alt mid-drag SHALL switch between the opposite-handle and
the reference-point anchor at once, without committing, even before the pointer
moves again. The Ctrl gestures (distort, Ctrl+Shift skew, Ctrl+Alt+Shift
perspective) SHALL take precedence over the Alt scale. A translation or
a scale SHALL carry the reference point with the box so it keeps its place on
the item; a rotation SHALL keep it at the rotation centre. A `Free` scale that
edits a projective base SHALL carry the reference point by the box's projective
map. Handle drags in `Skew` SHALL keep the opposite-handle anchor and the
reference point's document position fixed; the Free Transform Ctrl+Shift skew
shortcut SHALL also keep the reference point's document position fixed. A
`Distort` corner drag SHALL carry the reference point with the quad, preserving
the reference point's position within the box. A `Perspective` drag, and the
Free Transform Ctrl+Alt+Shift perspective drag, SHALL carry the reference point
by its bilinear position within the box. In a projective mode the W/H setters
SHALL be unavailable and the angle and H/V setters SHALL rotate/shear the live
quad about the reference point.

#### Scenario: Rotating about a moved pivot keeps it fixed

- **WHEN** the pivot is moved, the layer is moved, and then the angle is set to 30°
- **THEN** the pixel at the pivot's image position is unchanged by the rotation

#### Scenario: Relative X/Y is an offset from the origin

- **WHEN** relative mode is on and X is set to 10
- **THEN** the pivot's x equals the session origin's x plus 10

#### Scenario: Link applies one factor to both axes

- **WHEN** W is set to 150 with the link on
- **THEN** both the horizontal and vertical scale are 1.5

#### Scenario: H skew shears the layer

- **WHEN** H is set to 30° and the session commits
- **THEN** the layer's vertical edges deviate 30° from vertical and one `"Free Transform"` state is recorded

#### Scenario: A Distort corner drag carries the reference point [distort_pivot_carry]

- **WHEN** a `Distort` corner drag moves the box
- **THEN** the reference point moves with the box and keeps its position within it

#### Scenario: A Perspective drag carries the reference point [perspective_pivot_carry]

- **WHEN** a `Perspective` drag spreads one edge of a box whose reference point is at the centre
- **THEN** the reference point stays at the average of the quad's corners

#### Scenario: The pivot follows a move and an off-anchor scale [pivot_follows_move_and_scale]

- **WHEN** a `Free` session moves the box and then scales it with a handle whose opposite anchor is away from the pivot
- **THEN** the pivot keeps its source-frame place and its document position follows the box

#### Scenario: A Free scale of a projective base carries the pivot [pivot_follows_base_scale]

- **WHEN** a `Free` session with a projective base scales the box by dragging a handle
- **THEN** the reference point moves with the box's projective map and keeps its relative place in it

#### Scenario: Rotation keeps the pivot at the rotation centre [pivot_stays_during_rotation]

- **WHEN** a `Free` session rotates the box by dragging the rotate band
- **THEN** the pivot's document position is unchanged and remains the rotation centre

#### Scenario: Alt corner drag scales about the reference point [alt_scale_corner]

- **WHEN** a `Free` session's reference point is moved off-centre and a corner
  handle is dragged with Alt held
- **THEN** the reference point's document position is unchanged, every corner
  moves away from it by the same per-axis factor, and the opposite corner moves

#### Scenario: Alt side drag scales one axis about the reference point [alt_scale_edge]

- **WHEN** a side handle is dragged with Alt held, the pointer also moving
  along the side
- **THEN** the opposite side moves the other way, the reference point's document
  position is unchanged, and the box's extent on the other axis is unchanged

#### Scenario: Alt with Shift scales proportionally about the reference point [alt_scale_shift]

- **WHEN** a corner handle is dragged with Alt and Shift held
- **THEN** the horizontal and vertical scales are equal and the reference point's
  document position is unchanged

#### Scenario: Toggling Alt mid-drag switches the anchor without committing [alt_scale_toggle]

- **WHEN** a corner drag is under way and Alt is pressed, released, and pressed
  again with the pointer still
- **THEN** the box switches to the reference-point scale, back to the
  opposite-handle scale, and again to the reference-point scale, the session
  stays open, and no history state is recorded

#### Scenario: Alt scales about the reference point in Scale mode [alt_scale_mode]

- **WHEN** an `Edit > Transform > Scale` session drags a corner with Alt held
- **THEN** the reference point's document position is unchanged

#### Scenario: Alt scales a projective-base box about the reference point [alt_scale_base]

- **WHEN** a `Free` session with a projective base drags a handle with Alt held
- **THEN** the reference point's document position is unchanged and the
  opposite side moves

#### Scenario: Ctrl with Alt still distorts a corner [alt_scale_ctrl]

- **WHEN** a corner is dragged in `Free` with Ctrl and Alt held
- **THEN** only the dragged corner moves, as in the Ctrl distort
