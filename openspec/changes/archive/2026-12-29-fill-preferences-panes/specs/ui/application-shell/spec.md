## MODIFIED Requirements

### Requirement: Interface theme with brightness levels and number field

The system SHALL apply a dark application theme through a single `Theme` unit as
the source of truth, and SHALL offer four interface brightness levels applied at
runtime. Brightness SHALL step down and up with `Shift+F1` and `Shift+F2`, and
the selected level SHALL persist across restart. The Interface preferences pane
SHALL present Brightness as a numeric spin box with up and down arrows, aligned
on the left with the Theme field; stepping or typing a value SHALL
apply and persist the selected level.

#### Scenario: Theme applies at startup
- **WHEN** the frame is shown
- **THEN** the frame chrome uses the dark theme rather than the platform default

#### Scenario: Brightness shortcut steps the level
- **WHEN** `Shift+F2` is pressed
- **THEN** the interface brightness increases by one level and is reflected immediately

#### Scenario: Brightness persists
- **WHEN** the brightness level is changed and the application restarts
- **THEN** the selected level is restored

#### Scenario: Brightness number field steps and aligns [brightness_pref_field]
- **WHEN** the Interface preferences pane is opened and the Brightness spin box arrows or value are used
- **THEN** the number field shows the selected level with up and down arrows, its left edge aligns with the Theme field, the shell restyles, and the level persists
