## MODIFIED Requirements

### Requirement: Drag a guide from a ruler

A left-button drag starting on the top ruler SHALL place a horizontal guide,
and one starting on the left ruler a vertical guide, at the whole document
pixel under the release, recording one "New Guide" history state. While View >
Snap applies, the position under the pointer SHALL first snap to the enabled,
shown grid, slice, layer and document-bounds targets (but not to other guides)
and the guide SHALL land on the whole pixel nearest the snapped position. A
release outside the canvas SHALL place nothing. Placing a guide while guides
are hidden SHALL show them.

#### Scenario: Drop a guide on the canvas

- **WHEN** the test drags from the top ruler to the canvas point over document row 20
- **THEN** the document has one horizontal guide at 20, the newest history state is "New Guide", and undo removes it

#### Scenario: A ruler guide snaps to the grid [ruler_guide_snaps]

- **WHEN** View > Snap and Snap To > Grid are on, the grid is shown every 24 pixels, and a guide is dragged from the left ruler to the canvas point over column 22
- **THEN** the new vertical guide is at 24

#### Scenario: Release off the canvas

- **WHEN** a drag from the left ruler is released back over the ruler
- **THEN** no guide is added and no history state is recorded

### Requirement: Move and delete guides

While guides are shown and unlocked, a left press within 4 screen pixels of a
guide with the Move tool active, or with any tool while `Ctrl` is held, SHALL
drag that guide instead of reaching the tool; the release SHALL record one
"Move Guide" state at the whole pixel under the cursor, or one "Delete Guide"
state when released outside the canvas. While View > Snap applies, a dragged
guide SHALL snap to the enabled, shown grid, slice, layer and document-bounds
targets (but not to other guides) before it is rounded to a whole pixel. Locked
or hidden guides SHALL NOT be picked up.

#### Scenario: Move then delete

- **WHEN** the test drags a vertical guide at 30 to the canvas point over column 45 with the Move tool, then drags it off the canvas
- **THEN** the guide is first at 45 with the newest state "Move Guide", then gone with the newest state "Delete Guide"

#### Scenario: A moved guide snaps to a slice edge [guide_drag_snaps]

- **WHEN** View > Snap and Snap To > Slices are on, slices are shown with a user slice whose left edge is at 60, and a vertical guide is dragged to the canvas point over column 57
- **THEN** the guide is at 60 with the newest state "Move Guide"

#### Scenario: Locked guides stay put

- **WHEN** `View > Lock Guides` is on and the Move tool presses on a guide
- **THEN** the guide does not move and no guide history state is recorded

### Requirement: Ruler origin

Dragging the rulers' intersection onto the canvas SHALL set the ruler origin in document coordinates. The ruler ticks and displayed coordinates SHALL follow the origin as the canvas pans and zooms. The origin SHALL default to the document top-left and be isolated per view. While View > Snap applies, the released point SHALL snap to the enabled, shown guides, grid lines, slice edges, layer edges and document bounds; with View > Snap off the origin SHALL be the released document point. Changing the origin SHALL NOT change document pixels or history.

#### Scenario: Drag origin and navigate [ruler_origin_drag]

- **WHEN** the user drags the intersection to a canvas point, pans and zooms, and changes the ruler unit
- **THEN** both rulers and the Ruler and Info coordinate readouts measure from that document point in the selected unit and the document history is unchanged

#### Scenario: Origin placement snaps to targets [ruler_origin_snaps]

- **WHEN** View > Snap is on and the user releases the origin one pixel from a visible vertical guide and a visible horizontal guide
- **THEN** the origin is at the guides' intersection

#### Scenario: Origin placement near targets [ruler_origin_unsnapped]

- **WHEN** View > Snap is off and the user releases the origin near a visible guide, grid line or slice edge
- **THEN** the origin remains at the released document point without snapping

#### Scenario: Independent views [ruler_origin_views]

- **WHEN** the user moves the origin in one view and opens or selects another view
- **THEN** the other view retains its own origin, initially the document top-left
