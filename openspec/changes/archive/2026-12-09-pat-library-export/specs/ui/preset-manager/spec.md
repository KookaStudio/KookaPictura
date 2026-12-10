## ADDED Requirements

### Requirement: Patterns Save Set exports an Adobe library

Save Set on the Patterns page SHALL offer an Adobe `.pat` library export in
addition to the native set. The exported library SHALL preserve the current
list order, names, pixels and alpha, and SHALL resolve built-in pattern entries
to their tiles. An entry that cannot be represented SHALL be reported before
the destination is replaced.

#### Scenario: Patterns save as an Adobe library [preset_ui_pattern_pat]

- **WHEN** the user saves the current Patterns list, including a default built-in entry, through the Adobe `.pat` filter and reloads it
- **THEN** the reloaded list has the same order, names and tile pixels as the exported list
