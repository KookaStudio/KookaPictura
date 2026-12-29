# ui/rulers-and-guides Specification

## Purpose
The Rulers toggle and the guides shown along the canvas edges.

## Requirements

### Requirement: Rulers toggle

`View > Rulers` (`Ctrl+R`) SHALL be a checkable command that shows or hides a
horizontal ruler above and a vertical ruler left of every open document
canvas. The rulers SHALL measure from the current ruler origin in the
ruler unit at the document's resolution, SHALL label distances from 0 without
a sign, SHALL follow the canvas pan and zoom, choosing a labelled major step
of 1, 2, or 5 × 10ⁿ units at least 50 screen pixels apart (eighths for a
1-inch step), and SHALL mark the cursor position. The setting SHALL be global,
off by default, and persisted in the session store.

#### Scenario: Toggle and persist

- **WHEN** `tst_rulers_guides` dispatches `View > Rulers` on a fresh session and saves the session
- **THEN** both rulers of the open document are visible, the stored `rulersVisible` is true, and dispatching again hides them

#### Scenario: Ruler scale follows zoom

- **WHEN** the ruler step is computed for pixels at zoom 1, 0.1, and 8, and for inches at 72 screen pixels per inch
- **THEN** the pixel major steps are 50, 500, and 10, and the inch step is 1 inch in eighths, each at least 50 screen pixels apart

### Requirement: Ruler units

The rulers SHALL default to inches (CS6's default) and a right-click on either
ruler SHALL offer Pixels, Inches, Centimeters, Millimeters, Points (72 per
inch), Picas, and Percent (of the document's width or height). The chosen unit
SHALL apply to both rulers of every document and be persisted.

#### Scenario: Pick a unit

- **WHEN** the test reads the rulers of an 80×60, 72 ppi document and then picks Percent
- **THEN** the rulers start in inches at 72 pixels per unit, then both read percent at 0.8 and 0.6 pixels per unit, and the stored `rulerUnit` is Percent

### Requirement: Units & Rulers preferences

`Edit > Preferences > Units & Rulers` SHALL be a real page (#299) whose Rulers
menu sets the ruler unit, kept in sync with the rulers' context menu, and
whose Point/Pica Size (PostScript 72 or Traditional 72.27 points per inch)
sets the points and picas rulers; both SHALL be persisted. A double-click on a
ruler SHALL open the page. Column Size width and gutter SHALL be editable and
persisted for use by Image Size. Type and New Document Preset Resolutions SHALL
be editable and persisted; `ui/preference-panes` states what they change.

#### Scenario: Pick a unit and point size on the page

- **WHEN** the test picks Points on the page, then Traditional, then picks Centimeters from a ruler's context menu, and double-clicks a ruler
- **THEN** both rulers read points at 1 then 72/72.27 pixels per unit, the stored `rulerUnit` / `traditionalPoints` follow, the page shows Centimeters, and the double-click shows the Units & Rulers page

#### Scenario: Edit and persist column dimensions [column_preferences]

- **WHEN** the user edits Column Size width and gutter in Units & Rulers, saves the preferences, reopens the page, and uses Columns in Image Size
- **THEN** the saved values are shown and determine the Image Size width, and Type and New Document Preset Resolutions are enabled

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

### Requirement: Guide view commands

`View > Show > Guides` (`Ctrl+;`) and `View > Lock Guides` (`Alt+Ctrl+;`)
SHALL be checkable, global, persisted toggles (shown and unlocked by
default). `View > Clear Guides` SHALL remove every guide of the active
document in one "Clear Guides" state and SHALL be disabled when it has none.
`View > New Guide…` SHALL ask for an orientation and a pixel position and add
that guide in one "New Guide" state. While `View > Extras` is off, guides SHALL
be hidden without changing the Show checkmark, and turning Extras on SHALL
restore them when the Show toggle is on. Placing a guide while guides are hidden
SHALL enable the Show > Guides toggle and turn Extras on so the new guide is
visible.

#### Scenario: Clear and new guide

- **WHEN** the test adds two guides, dispatches Clear Guides, then accepts the New Guide dialog with Vertical at 12
- **THEN** Clear Guides leaves none in one state, it is then disabled, and the dialog adds one vertical guide at 12

#### Scenario: Extras hides guides [guides_extras]

- **WHEN** guides are shown and the user turns Extras off, then on
- **THEN** the guides disappear and return with the Show checkmark unchanged

#### Scenario: Placing a guide while hidden shows it [guides_place_shows]

- **WHEN** Guides is hidden by the Show toggle or by Extras off and the user drags a new guide from a ruler
- **THEN** the Show toggle is checked, Extras is on, and the new guide is visible

### Requirement: Guides preferences

`Edit > Preferences > Guides, Grid, & Slices` SHALL be a real page whose
Guides group offers a colour (Light Blue, Light Red, Green, Medium Blue,
Yellow, Magenta, Cyan, Light Gray, Black, Custom…; default Cyan
`#4AFFFF`) with a swatch, and a style (Lines, Dashed Lines; default Lines).
A change SHALL apply to every open canvas and be persisted. The Grid group
SHALL be live as specified by `ui/view-menu`. The Smart Guides and Slices
groups SHALL show their CS6 defaults disabled.

#### Scenario: Colour and style apply and persist

- **WHEN** the test selects Magenta and Dashed Lines on the page and reloads the session
- **THEN** the canvas draws guides in `#FF4AFF` dashed, and the stored `guideColor` / `guideDashed` are `#ff4aff` / true

#### Scenario: The Grid group is live [grid_prefs_group]

- **WHEN** the test opens Guides, Grid, & Slices and changes the Grid colour, style, interval and subdivisions
- **THEN** the controls are enabled, the canvas grid updates, and the values persist across a reload

### Requirement: Guide and ruler toggles skip loading documents

A guide or ruler toggle, and every refresh of the shared guide view state, SHALL
skip a document entry whose canvas or canvas host has not been created yet (a
document still loading) and SHALL NOT dereference that null pointer. The toggle
SHALL still update the persisted state. When the open completes and the canvas
is created, the new canvas SHALL receive the current ruler, guide, and
smart-guide state.

#### Scenario: Toggling while a document loads does not crash

- **WHEN** an open is held in flight with `setOpenDelayForTest` and the user dispatches `View > Rulers` and `View > Show > Guides`
- **THEN** no crash occurs, both flags change, and the completed document shows rulers and guides in the new state

### Requirement: Ruler labels use the system numeric locale

Ruler tick labels and displayed ruler-based measurements SHALL use the system
numeric locale independently of the UI language. Locale-aware formatting SHALL
preserve the existing units, precision, and mapping between ticks and document
positions. Calibrated ruler length in the options bar SHALL also use the
system numeric locale while preserving its unit and canonical numeric value.

#### Scenario: Calibrated ruler length uses the numeric locale [loc_calibrated_ruler]

- **WHEN** a calibrated ruler length is fractional under a comma-decimal locale
- **THEN** the options bar displays a comma decimal with the existing unit and
  precision, while the underlying calibrated value remains numeric and unchanged

#### Scenario: Ruler values use a comma decimal [loc_ruler_values]

- **WHEN** a ruler tick and a displayed ruler-based measurement each show a
  fractional value under a comma-decimal numeric locale
- **THEN** their numbers use a comma, retain the existing units and precision,
  and represent the same document positions as under a period-decimal locale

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
