## MODIFIED Requirements

### Requirement: Preferences dialog

The system SHALL provide a Preferences dialog with `General` and `Interface`
panes, reachable from the tab menu's `Interface Options…` and, when the command
tree's `Edit > Preferences > General` leaf is implemented, from
`Edit → Preferences…`. The General pane SHALL expose `Use Shift Key For Tool
Switch`. The Interface pane SHALL expose `Auto-Collapse Iconic Panels` and
`Auto-Show Hidden Panels`;
applying a change SHALL persist it and apply it to the toolbox and column
without a restart. CS6 panes without a page SHALL be listed and disabled.

#### Scenario: The Interface pane carries the preferences [m41_prefs]

- **WHEN** the Preferences dialog is opened
- **THEN** General shows `Use Shift Key For Tool Switch`, and Interface shows
  `Auto-Collapse Iconic Panels` and `Auto-Show Hidden Panels`

#### Scenario: A preference round-trips and applies [m41_prefs]

- **WHEN** `Use Shift Key For Tool Switch` is toggled off in the dialog and the
  session is saved and reloaded
- **THEN** the toolbox honours the off value and the store reads it back

#### Scenario: Unimplemented panes stay disabled [m41_prefs]

- **WHEN** the Preferences dialog is shown
- **THEN** the Cursors and 3D panes are disabled
