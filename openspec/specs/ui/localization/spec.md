# UI Localization Specification

## Purpose

Let users choose the language of the application interface and install their
own translations independently of the system's numeric locale.

## Requirements

### Requirement: Bundled interface catalogs

Release and development builds SHALL include a separate catalog for German,
Finnish, Arabic, and Hebrew. Each catalog SHALL cover app-owned presentation text in the Qt shell,
including menus, toolbox and flyouts, the Options bar for every tool, dockable
panel tabs and contents, dialogs, and status and error messages. Platform-owned
controls, document content, user names, and external names follow their existing
sources. Labels SHALL remain independent of command IDs, panel IDs, control
values, and persisted formats. English source text SHALL be used for every
message absent from the active catalog.

#### Scenario: Each bundled language translates the agreed surfaces [loc_bundled]

- **WHEN** the app starts with System selected and the system requests German,
  Finnish, Arabic, or Hebrew, including a regional variant such as `de-AT`,
  `fi-FI`, `ar-EG`, or `he-IL`
- **THEN** the corresponding bundled catalog translates menu labels and
  commands, tool names and tooltips, and the agreed common dialogs

#### Scenario: Panel tabs and their contents use the selected language [loc_panel_contents]

- **WHEN** the shell opens under a bundled language and shows a dockable panel
- **THEN** its tab and contents use the active language, and panel identity in
  session layout and Window-menu dispatch stays stable

#### Scenario: Tool options use the selected language [loc_tool_options]

- **WHEN** the Options bar displays a tool under a bundled language
- **THEN** labels, choices, and tooltips use the active language while the
  controls continue to submit the same tool settings

#### Scenario: Additional dialogs use the selected language [loc_additional_dialogs]

- **WHEN** a standalone dialog for an editing command opens under a bundled language
- **THEN** its app-owned controls use the active language while choices retain
  their original semantic values

#### Scenario: System uses English when preferred or when no catalog matches [loc_unsupported]

- **WHEN** System is selected and either the OS prefers English to other
  supported languages or it supplies no matching language
- **THEN** the app displays English source text

#### Scenario: Missing translations and command identities [loc_source_fallback]

- **WHEN** the active catalog has no translation for a displayed action and
  another action has a translation
- **THEN** the first action displays its English label and the translated
  action still dispatches through its original command identity and shortcut

#### Scenario: Dynamically populated menus retain their identity [loc_dynamic_menus]

- **WHEN** the interface uses a bundled language and recent files and
  workspaces are available
- **THEN** Open Recent and Workspace populate their entries and dispatch the
  chosen entry using the original menu and command identities

### Requirement: Deterministic existing self-test

The existing self-test SHALL run with English UI and C numeric locale regardless
of the launch environment, preserving its existing checks and tokens. Localized
startup SHALL be covered by Qt Test without adding self-test tokens.

#### Scenario: Self-test under a non-English environment [loc_selftest_locale]

- **WHEN** the existing self-test starts under non-English UI and comma-decimal
  numeric locale environment settings
- **THEN** its existing checks use English UI and C numeric formatting and pass

### Requirement: Import a local community catalog

Preferences → Interface → Language SHALL provide **Import Translation** for a
local Qt Linguist source file (`.ts`). The supported entries SHALL be finished,
context-based, singular messages identified by their English source text and
optional disambiguation. Unfinished and unsupported entries SHALL remain eligible
for English source fallback. The app SHALL list a successfully imported catalog
as a separate language choice and retain it in the user's app data independently
of the source file's location. Import alone SHALL leave the selected language
unchanged.

The app SHALL validate the file before publishing it. A malformed, incompatible,
unreadable, or oversized file SHALL show an import error and preserve existing
catalogs and the selected language. If the chosen import cannot be used at
startup, the app SHALL continue with the System choice. The import flow SHALL
accept data from the selected file without resolving references to other files
or network resources.

Translated text SHALL render as plain text at plain-text display sites. At sites
with intentional app-owned markup, the application SHALL control the markup
and escape translated text before inserting it.

#### Scenario: Imported markup renders as text [loc_import_plain_text]

- **WHEN** a valid imported catalog supplies rich-text-looking content for a
  plain Preferences label
- **THEN** the label displays the literal content without interpreting markup

#### Scenario: Import and select a community translation [loc_import]

- **WHEN** a valid partial community catalog is imported, the original file is
  removed, and the catalog is selected in Preferences
- **THEN** the current interface stays in its current language, the next launch
  uses the installed catalog even when its language differs from the system
  language, and missing entries display English source text

#### Scenario: A failed import preserves the current choice [loc_import_invalid]

- **WHEN** the file picker returns a malformed, incompatible, unreadable,
  oversized, or externally referencing catalog
- **THEN** an import error is shown, no new catalog is selectable, and the
  previous selection and installed catalogs remain intact

#### Scenario: An unavailable import falls back to System [loc_import_missing]

- **WHEN** the selected imported catalog is missing or unusable at startup
- **THEN** the app opens with the bundled catalog selected by the system UI
  language, or English if there is no match

### Requirement: Language selection applies immediately

Preferences → Interface → Language SHALL offer System, English, Deutsch,
Suomi, العربية, עברית, and successfully imported translations. System SHALL select the first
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

#### Scenario: Bundled Arabic and Hebrew can be selected [loc_bundled_rtl]

- **WHEN** the user selects العربية or עברית in Preferences
- **THEN** the running interface uses the selected catalog and right-to-left layout immediately,
  and the next launch keeps that choice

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
