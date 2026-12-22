## MODIFIED Requirements

### Requirement: Interface theme with brightness levels
The system SHALL apply a dark application theme through a single `Theme` unit as
the source of truth, and SHALL offer four interface brightness levels applied at
runtime. Brightness SHALL step down and up with `Shift+F1` and `Shift+F2`, and
the selected level SHALL persist across restart. The General preferences pane
SHALL present Brightness as a horizontal slider across the four levels with a
numeric field beside it; moving either control SHALL move the other and apply
and persist the selected level.

#### Scenario: Theme applies at startup
- **WHEN** the frame is shown
- **THEN** the frame chrome uses the dark theme rather than the platform default

#### Scenario: Brightness shortcut steps the level
- **WHEN** `Shift+F2` is pressed
- **THEN** the interface brightness increases by one level and is reflected immediately

#### Scenario: Brightness persists
- **WHEN** the brightness level is changed and the application restarts
- **THEN** the selected level is restored

#### Scenario: Brightness slider and numeric field stay in step [brightness_pref_slider]
- **WHEN** the Brightness slider is moved to another level, or a value is typed into the numeric field
- **THEN** the other control shows the same level, the shell restyles, and the level persists
