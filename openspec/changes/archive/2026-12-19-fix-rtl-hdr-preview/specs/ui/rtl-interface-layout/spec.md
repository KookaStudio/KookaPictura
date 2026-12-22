## ADDED Requirements

### Requirement: Panel tab drops follow the mirrored order

The shell SHALL resolve panel tab drops and show insertion indicators in the active interface direction.

#### Scenario: Drop a panel at a mirrored tab boundary [rtl_panel_tab_drop]

- **WHEN** a panel is dragged over a boundary between visible tabs in a right-to-left group
- **THEN** the indicator SHALL mark that boundary and dropping SHALL place the panel there
