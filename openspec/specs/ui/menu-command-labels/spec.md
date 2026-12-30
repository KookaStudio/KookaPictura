# ui/menu-command-labels Specification

## Purpose
Show command names, including their ampersands, correctly in menus and in the places that list commands.

## Requirements

### Requirement: Command names show their ampersands

A menu entry or submenu title created by the command registry SHALL show every `&` of its name as a literal character, in every interface language. This SHALL hold for catalogue labels, translated labels, user labels and labels from a label provider, and for a command's entry in a panel menu. Each label SHALL be escaped exactly once.

#### Scenario: Catalogue commands [mcl_catalogue]

- **WHEN** the menu bar is built
- **THEN** every command whose name contains `&`, among them Edit > Preferences > Units & Rulers, shows the `&` in its menu entry

#### Scenario: Translated commands [mcl_translated]

- **WHEN** the interface switches to a bundled language
- **THEN** every `&` in a translated command name is shown in its menu entry

#### Scenario: User and provider labels [mcl_dynamic]

- **WHEN** a user label or a label provider supplies a name containing `&`, and the menus refresh more than once
- **THEN** the entry shows one `&` for each one in the name

#### Scenario: New Window For names the document [mcl_new_window]

- **WHEN** the active document is named `R&D.png`
- **THEN** the arrange entry reads New Window For R&D.png

#### Scenario: Panel menu entries [mcl_detached]

- **WHEN** a panel menu lists a command whose name contains `&`
- **THEN** its entry shows the `&`, also after its state is refreshed

### Requirement: Panel menus and the workspace switcher show ampersands

Menu entries built from a panel's own text or from user-supplied names, and the workspace switcher in the options bar, SHALL show every `&` of their text as a literal character.

#### Scenario: Panel-built entries [mcl_panel_rows]

- **WHEN** the New Fill / Adjustment Layer menu, a layer's style menu and the Properties panel menu are opened
- **THEN** they show Black & White…, Bevel & Emboss… and Save Black & White Preset

#### Scenario: User-named entries [mcl_user_named]

- **WHEN** a menu lists a file, layer, preset, script or plug-in whose name contains `&`
- **THEN** its entry shows the `&`

#### Scenario: Workspace switcher [mcl_switcher]

- **WHEN** a workspace named `R&D` is active
- **THEN** the switcher reads R&D

### Requirement: Command lists show plain names

Help > Search and the Keyboard Shortcuts and Menus dialog SHALL show a command's `&` once, without menu escaping.

#### Scenario: Search and the dialog tabs [mcl_lists]

- **WHEN** Units & Rulers is listed in Help > Search, the Keyboard Shortcuts tab and the Menus tab
- **THEN** each shows one `&`
