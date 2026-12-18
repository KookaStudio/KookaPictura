# Future Live Language Switching: Draft Scenarios

## Purpose

This is a non-normative draft for a possible future shipping change. It is not a capability specification and does not describe implemented behavior. The current `ui/localization` restart and import requirements remain authoritative.

## Draft acceptance criteria

### Requirement: Complete live retranslation

A future live language switch should update app-owned interface text on existing and subsequently created menus, shortcuts, tool options, docked and floating panels, dialogs, and model-backed or cached displays. Missing translations should use source English. Command identities, shortcut bindings, control values, and user-authored text should remain unchanged.

#### Scenario: Existing and lazy surfaces [live_surfaces]
- **WHEN** a user switches between supported bundled languages with menus, a tool options page, a docked panel, a floating panel and a dialog already constructed and then opens a previously unconstructed surface
- **THEN** app-owned labels use the new language or source fallback and existing command IDs, shortcuts and control values remain unchanged

#### Scenario: Imported partial catalog [live_import]
- **WHEN** a user switches to an installed partial community catalog
- **THEN** supported messages use that catalog and missing messages use source English on existing and newly constructed surfaces

### Requirement: Preserve session and handle failures

A future switch should preserve open documents, unsaved edits, panel layout and the system numeric locale. A failed catalog load or preferences save should retain the previous active language and saved selection and report failure.

#### Scenario: Session survives a switch [live_state]
- **WHEN** the user switches languages with an unsaved document and customized panel layout
- **THEN** document content and dirty state, layout, and numeric formatting remain unchanged

#### Scenario: Catalog or preference failure [live_failure]
- **WHEN** the selected catalog cannot be loaded or the selection cannot be saved
- **THEN** the previous active language and saved selection remain in effect and the user is told of the failure

### Requirement: Coordinate interface direction

A future live direction change should preserve document coordinate and input behavior and panel layout identity while applying the direction appropriate to the active interface language.

#### Scenario: Switch between interface directions [live_rtl]
- **WHEN** the active language changes between left-to-right and right-to-left
- **THEN** interface chrome follows the new direction, canvas coordinates and interaction remain unchanged, and panel layout identity and user content are preserved

### Draft scenario: Successful selection persists

- **WHEN** a user successfully selects a language and later relaunches
- **THEN** the saved choice is applied on the next launch, with System and unavailable catalog behavior explicitly resolved in the shipping specification
