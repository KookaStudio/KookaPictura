## REMOVED Requirements

### Requirement: Interface theme with brightness levels

**Reason**: The General Brightness control is now a number field with step arrows, not a slider.

**Migration**: Use Interface theme with brightness levels and number field.

## ADDED Requirements

### Requirement: Interface theme with brightness levels and number field

The system SHALL apply a dark application theme through a single `Theme` unit as
the source of truth, and SHALL offer four interface brightness levels applied at
runtime. Brightness SHALL step down and up with `Shift+F1` and `Shift+F2`, and
the selected level SHALL persist across restart. The General preferences pane
SHALL present Brightness as a numeric spin box with up and down arrows, aligned
on the left with the other General fields; stepping or typing a value SHALL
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
- **WHEN** the General preferences pane is opened and the Brightness spin box arrows or value are used
- **THEN** the number field shows the selected level with up and down arrows, its left edge aligns with the other General fields, the shell restyles, and the level persists

## MODIFIED Requirements

### Requirement: Menu bar uses the native macOS menu bar

On macOS the application shell SHALL present its menus through the native
system-wide menu bar rather than drawing a menu bar inside the window, and SHALL
NOT disable native menu-bar use. On platforms without a native menu bar the
shell SHALL draw the menu bar inside the window. Entering a screen mode SHALL NOT
change which of these two presentations is in effect. The explicit menu
hierarchy SHALL be preserved: submenu actions SHALL opt out of macOS menu-role
relocation so the Preferences submenu remains under Edit on every platform.

#### Scenario: The native bar is used on macOS

- **WHEN** the frame is shown on macOS
- **THEN** the window's menu bar reports that it is the native menu bar and no
  menu bar is drawn inside the window frame

#### Scenario: The in-window bar is used elsewhere

- **WHEN** the frame is shown on a platform without a native menu bar
- **THEN** the window's menu bar is drawn inside the window frame

#### Scenario: Screen modes keep the platform presentation

- **WHEN** the frame enters or leaves Full Screen With Menu Bar and Full Screen
  modes on macOS
- **THEN** the menu bar continues to be presented by the system, and the shell
  does not switch to an in-window menu bar

#### Scenario: Application-menu roles are honoured on macOS

- **WHEN** the menus containing the About and Quit commands are built on macOS
- **THEN** those entries are eligible for placement in the macOS Application
  Menu through the platform's menu-role merging

#### Scenario: Edit > Preferences stays in the Edit menu [native_pref_menu]

- **WHEN** the menu bar is built
- **THEN** Edit contains the Preferences submenu and its menu action is not relocated to the Application Menu
