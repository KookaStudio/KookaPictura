## ADDED Requirements

### Requirement: Measurement Log exposes its panel commands and toolbar

The Measurement Log flyout SHALL list Set Measurement Scale, Select Data Points, and Record Measurements in its first group. Scale and data points SHALL expose the same choices and active settings as Image > Analysis. A second group SHALL list Select All, Deselect All, Export Selected, and Delete Selected in that order. The upper-right toolbar SHALL offer the same four table operations as icon buttons. The third menu group SHALL expose the checked Auto Display Panel option, followed by Close and Close Tab Group in the final group. Selection and export SHALL use the existing table projection.

#### Scenario: Measurement Log menu shares Analysis choices [ml_panel_menu]

- **WHEN** a user opens the panel flyout and uses its scale and data-point submenus
- **THEN** the commands are grouped in order and the controls operate on the same scale, available presets, and active settings as Image > Analysis

#### Scenario: Toolbar and flyout share table operations [ml_panel_actions]

- **WHEN** a user selects all rows using an icon button, deselects them using the flyout, and exports or deletes selected measurements
- **THEN** both entry points share selection state and the export and deletion operations retain the existing table behavior

## MODIFIED Requirements

### Requirement: Measurement Log uses a resizable workspace footer

In Extended, Measurement Log SHALL start in a resizable footer below the document canvas and within the side rails. Its tab and group SHALL use the regular workspace drag and docking routes, including side groups, rails, and columns. The footer SHALL support ordinary group drops and collapse when empty or when all its groups are hidden. The empty footer SHALL remain a drop target at the lower canvas edge. Window and Record Measurements SHALL use the tab's current workspace location. Docking placement SHALL persist in workspace and session layouts. Window > Panels > Measurement Log SHALL toggle it. A successful Record Measurements command SHALL reveal the footer when Auto Display Panel is enabled. Auto Display Panel SHALL default to enabled and persist across sessions. When disabled, recording SHALL retain the footer's visibility and still append measurements. The panel flyout SHALL close the footer. Temporarily hiding the panels SHALL hide the footer and restore its previous open state when panels return. Footer visibility and height SHALL persist across sessions. A legacy layout without a footer placement SHALL use the footer for Measurement Log, preserving its previously requested visibility.

#### Scenario: Commands open and close the Measurement Log footer [ml_footer_commands]

- **WHEN** a user opens Measurement Log from the Window menu, closes it from its flyout, and records a measurement
- **THEN** the same table is hosted beneath the canvas, resizes independently of the side rails, and reopens with its recorded rows

#### Scenario: Footer placement survives panel hide and session restore [ml_footer_session]

- **WHEN** the user resizes an open footer, temporarily hides panels and restores them, then reopens the application or restores an older layout
- **THEN** session restore keeps the footer's requested open state and height, and an older visible side-rail log restores below the canvas

#### Scenario: Auto Display controls successful recording reveal [ml_panel_auto]

- **WHEN** a user disables Auto Display, closes the footer, records a measurement, and then restores the saved session setting
- **THEN** recording adds a row without opening the footer, the Window command still opens it, and Auto Display stays disabled until explicitly reenabled

#### Scenario: Measurement Log uses shared docking routes [ml_panel_dock]

- **WHEN** a user drags the default footer tab into a side group or rail and later docks its group at the lower canvas edge
- **THEN** the panel uses the same group membership and drop behavior as the other workspace panels, the empty footer collapses, and the same log returns beneath the canvas

#### Scenario: Measurement Log restores its last docked placement [ml_panel_dock_restore]

- **WHEN** a user saves a workspace with Measurement Log docked on the side, closes the panel, and restores the session layout
- **THEN** Window and Record Measurements reveal the existing docked tab at the saved side location and a fresh layout defaults to the bottom
