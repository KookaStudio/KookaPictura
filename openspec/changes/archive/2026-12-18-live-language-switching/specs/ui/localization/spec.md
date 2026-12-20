# Localization Delta

## REMOVED Requirements

### Requirement: Language selection applies at startup

**Reason**: Language selection now retranslates the running interface immediately instead of requiring restart guidance.

**Migration**: Use *Language selection applies immediately*; saved selections and imported-catalog validation are unchanged, while restart-only behavior is retired.

## ADDED Requirements

### Requirement: Language selection applies immediately

Preferences → Interface → Language SHALL offer System, English, Deutsch,
Suomi, and successfully imported translations. System SHALL select the first
supported language in the OS's ordered UI language preferences, counting
source English as supported. An explicit selection SHALL override the system
UI language. The app SHALL prepare and validate the selected catalog before
publishing it, persist the selection, and apply it to the running interface
without requiring a restart. Existing preferences without a language selection
SHALL use System.

A changed selection SHALL become active only after a confirmed preferences
save and successful catalog publication. The write SHALL preserve unrelated
preferences. If preparation, publication, or saving fails, the selector SHALL
restore the last saved choice, show an error, and the previous active language
and saved selection SHALL remain in effect. The Language row SHALL not require
or offer restarting to apply the selection.

The UI language SHALL be independent of the system numeric locale.

#### Scenario: An explicit choice applies live [loc_explicit]

- **WHEN** the system UI language is German and the user selects Suomi in
  Preferences
- **THEN** the running interface retranslates to Finnish immediately, the
  selection is saved, and the next launch also uses Finnish

#### Scenario: Explicit English and switching back to System [loc_restore_system]

- **WHEN** the system UI language is Finnish and the user selects English and
  later selects System
- **THEN** the first selection changes the running interface to source English
  and the second changes it back to Finnish immediately

#### Scenario: System continues past an unavailable preferred catalog [loc_system_installed]

- **WHEN** a preferred operating-system UI language has no loadable bundled
  catalog and a later preferred language has one
- **THEN** System selects that later language at startup and on a live switch

#### Scenario: Numeric locale is independent of UI language [loc_independent]

- **WHEN** the interface language changes while the system numeric locale is
  German or Finnish
- **THEN** in-scope numeric fields and readouts keep the system comma decimal
  separator regardless of the UI language

#### Scenario: A failed switch preserves the last choice [loc_save_failure]

- **WHEN** the user changes the language and catalog preparation or the
  preferences store fails
- **THEN** the selector returns to the last saved choice, an error is shown,
  and the active language and saved language remain unchanged
- **AND** a later save of an unrelated preference retains the last saved
  language

### Requirement: Live retranslation preserves surfaces and state

The running shell SHALL retranslate app-owned interface text in place when a
live catalog is published, including existing and later-constructed menus,
commands, dynamic menus, shortcuts, Options bar controls, docked and floating
panel tabs and contents, retained dialogs, models, and status/tool readouts.
Missing translations SHALL use English source text. Retranslation SHALL
preserve command identities, shortcut bindings, control values and selections,
open documents and unsaved edits, panel layout identity, and user-authored
text.

#### Scenario: Existing and lazy surfaces retranslate [live_surfaces]

- **WHEN** a user switches between bundled languages with menus, an Options
  bar page, a docked panel, a floating panel, Preferences, File Info, and the
  Actions model already constructed, and then switches repeatedly
- **THEN** app-owned labels, titles, choices, and tool hints use the new
  language in place while command IDs, shortcuts, control values, document
  dirty state, layouts, and user content stay unchanged

#### Scenario: Imported partial catalog uses source fallback [live_import]

- **WHEN** a user switches to an installed partial imported catalog
- **THEN** supported messages appear in that catalog while missing messages
  display English source text on existing and newly constructed surfaces

#### Scenario: Session survives a switch [live_state]

- **WHEN** the interface language changes with an unsaved document, customized
  panel layout, and system numeric locale active
- **THEN** document content, dirty state, panel layout identity, and numeric
  formatting remain unchanged

#### Scenario: Failure retains the active language [live_failure]

- **WHEN** the selected catalog cannot be loaded or the preferences save fails
  during a live switch
- **THEN** the previous active language and saved selection remain in effect
  and the user is shown an error

#### Scenario: Background translation stays independent of live UI labels [live_background_text]

- **WHEN** a worker translates text while the application can switch interface languages
- **THEN** the worker SHALL be able to use Qt translation safely and its lookup
  SHALL NOT add an entry to the live GUI translation index

#### Scenario: User labels match an application label [live_user_labels]

- **WHEN** a user-authored name equals an application label and the user
  switches interface languages
- **THEN** the application label translates and the user-authored name stays
  verbatim in workspace controls, document titles and tabs, and Count groups

### Requirement: Live interface direction transition

A live switch SHALL apply the text direction of the installed catalog,
independent of the system numeric locale. RTL chrome SHALL mirror while
document and Blur Gallery canvases retain LTR coordinate and scroll behavior,
and panel layout identity and logical arrangement SHALL survive LTR↔RTL round
trips.

#### Scenario: Switch between interface directions [live_rtl]

- **WHEN** the active language changes between LTR and RTL catalogs with a
  document open
- **THEN** interface chrome follows the new direction, canvas coordinates and
  scrollbar direction remain stable, and document state and panel layout
  identity are preserved
