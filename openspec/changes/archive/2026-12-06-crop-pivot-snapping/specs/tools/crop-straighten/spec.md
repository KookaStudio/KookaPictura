## ADDED Requirements

### Requirement: Crop pivot marker and drag

While a crop box is shown the system SHALL draw a pivot marker at the crop's
rotation pivot. The pivot SHALL default to the centre of a box whenever that box
is created, adopted, reset, or the tool is activated, and SHALL remain at its
image position when the box is moved or resized afterwards. In the active crop
state a press within the marker's grab radius SHALL begin a pivot drag, and
pointer movement SHALL move the pivot freely in image space. The preview state
SHALL draw the marker but SHALL keep its existing draw/adopt press behaviour, so
the pivot is editable only once the crop is active. The marker SHALL be hidden
when no crop box is shown. The pivot SHALL be recorded in the crop session so
tool Undo/Redo restores it.

#### Scenario: The pivot starts at the box centre [lcp_pivot_default]

- **WHEN** the Crop tool is activated, a new box is drawn, or the box is reset
- **THEN** the pivot is at the centre of that box

#### Scenario: The marker follows the shown box [lcp_pivot_marker]

- **WHEN** a preview or active crop box is shown
- **THEN** the pivot marker is drawn at the pivot, and it is hidden when no box is shown

#### Scenario: Dragging the marker moves the pivot [lcp_pivot_drag]

- **WHEN** the active crop's pivot marker is pressed and dragged away from every snap anchor
- **THEN** the pivot moves with the pointer

#### Scenario: Moving the box leaves the pivot fixed [lcp_pivot_fixed_box]

- **WHEN** the box is moved or resized after the pivot has been placed
- **THEN** the pivot stays at its image position

#### Scenario: Tool undo restores the pivot [lcp_pivot_undo]

- **WHEN** the pivot is dragged and the crop session is undone and redone
- **THEN** the pivot returns to its previous position and then to the dragged position

### Requirement: Crop pivot snapping

While the pivot is dragged the system SHALL snap it to the nearest of the crop
box's nine anchors - the four corners, the four edge midpoints, and the centre -
when that anchor is within a screen-pixel threshold, and SHALL leave it at the
pointer position when no anchor is within the threshold. For a Classic box that
is turned on screen the anchors SHALL be the displayed box's anchors.

#### Scenario: Snap to a corner [lcp_pivot_snap_corner]

- **WHEN** the pivot is dragged within the threshold of a crop-box corner
- **THEN** the pivot is placed exactly on that corner

#### Scenario: Snap to an edge midpoint [lcp_pivot_snap_edge]

- **WHEN** the pivot is dragged within the threshold of a crop-box edge midpoint
- **THEN** the pivot is placed exactly on that midpoint

#### Scenario: Snap to the centre [lcp_pivot_snap_centre]

- **WHEN** the pivot is dragged within the threshold of the crop-box centre
- **THEN** the pivot is placed exactly on the centre

#### Scenario: No snap outside the threshold [lcp_pivot_no_snap]

- **WHEN** the pivot is dragged farther than the threshold from every anchor
- **THEN** the pivot follows the pointer with no snap

### Requirement: Crop pivot drives rotation and aspect ratio

Crop-box rotation SHALL turn the content about the crop pivot rather than about
the box centre (in Classic mode the box turns about the pivot over the fixed
image). Changing the aspect ratio on the options bar SHALL scale the active box
about the pivot, preserving the pivot's relative position in the box. The pivot
SHALL be the point used by the straighten preview and the straighten commit.

#### Scenario: Rotation turns about the pivot [lcp_rotation_about_pivot]

- **WHEN** the content is rotated after the pivot has been dragged off the box centre
- **THEN** the content turns about the pivot and the pivot keeps its position

#### Scenario: Ratio changes scale about the pivot [lcp_ratio_about_pivot]

- **WHEN** the aspect ratio changes while a box is active
- **THEN** the box scales about the pivot and the pivot's relative position in the box is preserved

#### Scenario: The commit uses the pivot [lcp_commit_pivot]

- **WHEN** a straighten crop is committed with a non-zero angle
- **THEN** the content is sampled from the rotation about the pivot

## MODIFIED Requirements

### Requirement: Straighten model

While a crop is active the system SHALL support a rotation angle applied to the
document content without tilting the crop box or the canvas frame. The crop box
SHALL remain axis-aligned and keep its position and size as the angle changes,
except that a finished straighten reference line SHALL shrink it about its
centre (see Straighten box fit); the content SHALL spin about the crop pivot.
The pivot SHALL default to the crop box centre and SHALL be draggable as
described by Crop pivot marker and drag; it SHALL remain fixed as the box is
moved afterwards, so repositioning the box leaves the content in place. The
displayed canvas SHALL remain axis-aligned and SHALL grow to the axis-aligned
bounding box of the rotated content, so no layer is truncated at the original
canvas edges. The canvas bounding box SHALL contain the rotated content for any
angle.

#### Scenario: The box holds while the content spins [lcs_box_fixed]

- **WHEN** a non-zero straighten angle is applied during an active crop
- **THEN** the crop box keeps its position and size and stays axis-aligned, while the content rotates about the pivot

#### Scenario: Moving the box leaves the content in place [lcs_move_keeps_content]

- **WHEN** the crop box is moved after a straighten angle has been set
- **THEN** the content stays in place and only the box moves

#### Scenario: The canvas grows to contain the rotated content [lcs_canvas_bbox]

- **WHEN** a non-zero straighten angle is applied to a non-square document
- **THEN** the canvas stays axis-aligned, its aspect ratio becomes the rotated content's bounding box, and no layer corner is cut off

#### Scenario: Default angle is a no-op

- **WHEN** the Crop tool is chosen and no rotation is applied
- **THEN** the model is identical to the axis-aligned crop with zero angle

### Requirement: Crop pointer cursors

While a crop is active the pointer cursor SHALL reflect the zone under the
pointer: the pivot cursor over the pivot marker in the active crop, a resize
cursor over a handle, the workspace default arrow over the box body, the rotate
cursor within the rotate band outside the box (from the resize margin out to the
100-pixel outer margin, including past the canvas edge), the workspace default
arrow beyond the outer margin, the new-crop crosshair only in the init mode
where no box is drawn, and the straighten cursor (a crosshair with a spirit
level) anywhere while the straighten line is armed. The pivot cursor SHALL win
over a handle or the box body under the same point. The cursor SHALL be
re-resolved on a modifier keypress (a Ctrl keypress arms the straighten line) or
a framework refresh (tool switch, canvas rebind) and SHALL NOT revert to the
tool's static cursor while the crop is active. The workspace default arrow SHALL
be the bare tool-arrow the tool cursors are built on (tip at the top left, a
vertical left edge, an up-right barb, a 0 degree notch, and a 45 degree edge back
to the tip; black with a white outline), used over the canvas and its
surrounding workspace; panels, menus, and dialogs SHALL keep the system cursor.

#### Scenario: Pivot cursor over the marker [lcp_cursor_pivot]

- **WHEN** the pointer is over the pivot marker in the active crop
- **THEN** the cursor is the pivot cursor, even when the marker lies on a handle

#### Scenario: Resize over a handle [lcs_cursor_handle]

- **WHEN** the pointer is over a crop handle away from the pivot
- **THEN** the cursor is the resize cursor for that handle

#### Scenario: Default arrow over the box [lcs_cursor_box]

- **WHEN** the pointer is over the crop box body away from the pivot
- **THEN** the cursor is the workspace default arrow

#### Scenario: Rotate outside the box [lcs_cursor_rotate]

- **WHEN** the pointer is outside the box beyond the resize margin but within the rotate band
- **THEN** the cursor is the rotate cursor, even past the canvas edge

#### Scenario: Default arrow beyond the band [lcs_cursor_far]

- **WHEN** the pointer is farther than the outer margin from the box
- **THEN** the cursor is the workspace default arrow

#### Scenario: New-crop in init mode [lcs_cursor_newcrop]

- **WHEN** no crop box is drawn (the init mode)
- **THEN** the cursor is the new-crop cursor

#### Scenario: A modifier keypress keeps the cursor [lcs_cursor_modifier]

- **WHEN** a modifier key is pressed while the crop is active
- **THEN** the cursor is re-resolved to the same zone, not reverted to the tool's static cursor

#### Scenario: Straighten armed [lcs_cursor_straighten]

- **WHEN** the straighten line is armed from the toggle or by holding Ctrl
- **THEN** the cursor is the straighten cursor over the canvas and its workspace
