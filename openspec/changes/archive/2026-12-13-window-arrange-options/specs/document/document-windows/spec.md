# document/document-windows

## ADDED Requirements

### Requirement: Arrange document layout presets

`Window > Arrange` SHALL provide the layout presets `Tile All Vertically`,
`Tile All Horizontally`, `2-up Horizontal`, `2-up Vertical`, `3-up Horizontal`,
`3-up Vertical`, `3-up Stacked`, `4-up`, and `6-up`, in that order, between the
Arrange submenu's start and `Consolidate All to Tabs`. Each preset SHALL lay
out every document window, floating ones included, as a tile pane in the
document area and replace the tab strip, as `Tile` does.

`Tile All Vertically` SHALL use one row with one column per window. `Tile All
Horizontally` SHALL use one column with one row per window. `2-up Vertical` and
`3-up Vertical` SHALL use two or three columns in one row. `2-up Horizontal`
and `3-up Horizontal` SHALL use one column of two or three rows. `3-up Stacked`
SHALL put the active window in a pane spanning both rows of the left column and
the other two windows in the right column's two rows. `4-up` SHALL use a 2×2
grid and `6-up` a 3×2 grid, filled in cycle order.

When more windows are open than a preset's block holds, the block SHALL repeat
below the previous one for the remaining windows. A partial last block SHALL
use only the rows its panes need. Choosing a preset while already tiled SHALL
change the layout without leaving tiling. Every preset SHALL be disabled with
fewer than two document windows.

#### Scenario: Tile All Vertically and Horizontally [dtw_arrange_tile_all]
- **WHEN** three documents are open and the user chooses `Tile All Vertically`,
  then `Tile All Horizontally`
- **THEN** the first layout has three columns in one row and the second has one
  column of three rows, with the panes in cycle order

#### Scenario: 2-up presets [dtw_arrange_up2]
- **WHEN** two documents are open and the user chooses `2-up Horizontal`, then
  `2-up Vertical`
- **THEN** the first layout stacks the two panes in one column and the second
  places them side by side in two columns

#### Scenario: 3-up presets [dtw_arrange_up3]
- **WHEN** three documents are open and the user chooses `3-up Horizontal`,
  then `3-up Vertical`
- **THEN** the first layout stacks three panes in one column and the second
  places them side by side in three columns

#### Scenario: 3-up Stacked [dtw_arrange_stacked]
- **WHEN** three documents are open, the second is active, and the user
  chooses `3-up Stacked`
- **THEN** the active window's pane spans both rows of the left column, the
  other two panes stack down the right column, and the active window stays
  active

#### Scenario: 4-up and 6-up [dtw_arrange_grid]
- **WHEN** four documents are open and the user chooses `4-up`, then six
  documents are open and the user chooses `6-up`
- **THEN** the first layout is a 2×2 grid and the second is a 3×2 grid

#### Scenario: Extra documents repeat the block [dtw_arrange_repeat]
- **WHEN** three documents are open and the user chooses `2-up Vertical`
- **THEN** the third document starts a second block below the first pair and
  the right-hand cell of that second block stays empty

#### Scenario: Switching a preset while tiled [dtw_arrange_switch]
- **WHEN** four documents are tiled in the default grid and the user chooses
  `Tile All Horizontally`
- **THEN** the same four panes remain tiled in one column of four rows

#### Scenario: Presets need two windows [dtw_arrange_layout_disabled]
- **WHEN** one document is open
- **THEN** every Arrange layout preset is disabled

### Requirement: Match Rotation

`Window > Arrange > Match Rotation` SHALL set every other document window's
canvas rotation to the active window's canvas rotation. It SHALL apply to
windows in every host and SHALL be disabled with fewer than two document
windows. CS6's exact presence and behavior are not verified; this rule is an
owner-requested extension.

#### Scenario: Match Rotation [dtw_match_rotation]
- **WHEN** the active window's canvas is rotated 30°, another window's canvas is
  at 0°, and the user chooses `Match Rotation`
- **THEN** the other window's canvas is at 30° and the active window is
  unchanged

### Requirement: Arrange menu sections

`Window > Arrange` SHALL split its commands into four sections with separators
after `Consolidate All to Tabs`, after `Float All in Windows`, and after
`Match All`. The first section SHALL hold the layout presets and `Consolidate
All to Tabs`, the second `Cascade` through `Float All in Windows`, the third
the Match commands, and the fourth `New Window For [file]`.

#### Scenario: Arrange sections [dtw_arrange_menu_sections]
- **WHEN** the user opens the `Window > Arrange` submenu
- **THEN** the layout presets precede a separator, followed by `Cascade` through
  `Float All in Windows`, a separator, the Match commands, a separator, and
  `New Window For [file]`
