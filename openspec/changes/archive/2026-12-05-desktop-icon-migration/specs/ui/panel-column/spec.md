# ui/panel-column delta

## MODIFIED Requirements

### Requirement: Corner action button visibility

Each panel group's header SHALL always show the full tab bar and the corner
context-action button together, including at the column's minimum width. Tab
text SHALL elide rather than push the corner button out, the header SHALL reserve
the corner button's width, and the column's minimum-width calculation SHALL
account for the corner button. The corner button SHALL NOT be clipped or pushed
outside the group header at the minimum width. The corner button SHALL use the
bundled menu glyph (`panel.menu`) without a text character,
SHALL be vertically centred in the header row, and SHALL keep a right margin from
the group's right edge.

#### Scenario: The corner button stays visible at minimum width [m43_corner]

- **WHEN** the column is at its minimum width
- **THEN** the corner context-action button is fully inside the group's
  tab-header row and is not clipped

#### Scenario: Tab text elides instead of hiding the corner button [m43_corner]

- **WHEN** the group's available tab-bar width is less than the tab text needs
- **THEN** the tab text elides and the corner button remains visible

#### Scenario: The corner button uses the menu glyph [pc_corner_menu_glyph]

- **WHEN** a group header's corner button is shown
- **THEN** it draws the bundled `panel.menu` glyph, centred vertically with a
  right margin from the group's right edge

### Requirement: Flyout close control

While a group is hosted in a flyout, its header corner SHALL show a close
control immediately to the left of the per-widget context-menu button. The
control SHALL use the bundled right-facing double-chevron glyph
(`panel.columnsTwo`) and SHALL be hidden while the group is docked or hosted in a
floating overlay. Activating it SHALL hide the flyout and restore the group to
its column position. This control and clicking a panel icon in the same column
SHALL be the only user-initiated close paths; clicking elsewhere and pressing
Escape SHALL NOT close the flyout.

#### Scenario: The close control sits left of the widget menu [pc_flyout_close_placement]

- **WHEN** a group is shown in a flyout
- **THEN** a chevrons-right close control is visible immediately to the left of
  the per-widget context-menu button in the header corner

#### Scenario: The close control hides the flyout [pc_flyout_close_action]

- **WHEN** the flyout close control is activated
- **THEN** the flyout is hidden and the group returns to its column position

#### Scenario: The close control is flyout-only [pc_flyout_close_visibility]

- **WHEN** the same group is docked or floating
- **THEN** its flyout close control is not visible
