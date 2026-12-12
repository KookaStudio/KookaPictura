# Spec Delta

## MODIFIED Requirements

### Requirement: Quick Compare view modes
The comparison SHALL offer three view modes: Left/Right Split View, Top/Bottom
Split View, and Single View. Left/Right Split View SHALL be the default for a
canvas window's first comparison, and a window SHALL reopen in its last mode. A
split SHALL show the before image on the left (or top) side of a divider and the
live canvas on the right (or bottom) side. The divider SHALL be a one-pixel
white line across the visible document with a round handle at its middle.
Dragging the line or the handle SHALL move it, kept within the document's
visible bounds so the split never leaves the image. The divider position SHALL
be a fraction of the canvas widget, starting at one half, so it stays put on
screen while the image is zoomed or panned as long as the document covers that
position; a divider at a document edge SHALL follow that edge. The drawn line,
the Before clip and the grab zone SHALL all derive from the same clamped
position. Single View SHALL first show the before image. A left click on the
canvas that does not drag, or the Show After / Show Before row of the compare
bar's "…" menu, SHALL flip Single View between before and after. A small
"Before" or "After" label SHALL name the side shown in Single View, and each
side of a split SHALL be labelled the same way. Choosing a mode in either
compare bar SHALL update the other bar.

#### Scenario: Left/right split [qc_split_lr]
- **WHEN** the comparison starts on a document whose before and after differ
- **THEN** pixels left of the divider show the before image, pixels right of it
  show the live canvas, and the divider starts at half the canvas width

#### Scenario: Top/bottom split [qc_split_tb]
- **WHEN** the user chooses Top/Bottom Split View
- **THEN** pixels above the divider show the before image and pixels below it
  show the live canvas

#### Scenario: Dragging the divider [qc_divider_drag]
- **WHEN** the user drags the divider to a quarter of the canvas width
- **THEN** the before side ends at the new position, the document is unchanged,
  and no tool receives the drag

#### Scenario: Divider stays inside the document [qc_divider_bounds]
- **WHEN** the document is zoomed out with empty canvas around it, and the user
  drags the divider past the document's left, right, top, or bottom edge
- **THEN** the divider pins to that edge, the split stays within the image, and
  the whole document shows the side the divider leaves visible

#### Scenario: Line and grab zone stop at the document [qc_divider_chrome]
- **WHEN** the document is smaller than the canvas and the divider is inside it
- **THEN** the drawn line and handle stop at the document edges, and a press in
  the empty margin at the divider column pans instead of grabbing the divider

#### Scenario: Rotated view clamps to the rotated document [qc_divider_rotated]
- **WHEN** Rotate View is turned and the divider is dragged past the document's
  visible edge
- **THEN** the divider pins to the rotated document's edge rather than the
  canvas widget's edge

#### Scenario: Divider stays on screen while panning [qc_divider_pan]
- **WHEN** the user pans or zooms the canvas during a split comparison
- **THEN** the divider keeps its position in the canvas widget

#### Scenario: Single View flips on click [qc_single_toggle]
- **WHEN** the user chooses Single View, then clicks the canvas without dragging,
  then uses the "…" menu row
- **THEN** the canvas first shows the before image labelled "Before", the click
  shows the live canvas labelled "After", and the menu row flips back to Before

#### Scenario: Both bars stay in sync [qc_mode_sync]
- **WHEN** the user changes the mode in the floating compare bar
- **THEN** the options-bar mode menu shows the same mode, and the reverse holds

#### Scenario: A window remembers its mode [qc_mode_remembered]
- **WHEN** a comparison ends in Top/Bottom Split View and is entered again in the
  same window
- **THEN** it opens in Top/Bottom Split View
