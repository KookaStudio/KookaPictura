# Design

## Context

`main.cpp` keeps the translator returned by `installUiTranslation` alive and constructs the main window after installation. `frame_preferences.cpp` saves a selection and compares it with the startup choice, offering a restart; the current localization spec requires this behavior. `installUiTranslation` combines resolution, fallback, loading and installation, so it does not expose a distinct success/failure result for an explicit candidate. The existing community translator uses validated local data. `uiNumericLocale()` is independent of the selected language.

The archived localization design intentionally deferred live retranslation because already constructed widgets and models retain text. Command labels derive from stable canonical identities (`commands.cpp`), while `panel_host_build.cpp` passes translated names at panel construction and `preferences_dialog.cpp` constructs labels once. Several dialogs are constructed lazily. These examples demonstrate the issue but are not an exhaustive inventory.

## Goals / Non-Goals

Recommend a safe path and identify experiments needed before committing to a shipping implementation. This investigation does not change the restart contract or claim all UI surfaces have been retranslated. The non-normative `target-scenarios.md` records possible future acceptance criteria; a later shipping change must modify the restart and imported-catalog requirements before its own archive.

## Decisions

Retain restart selection until complete coverage is demonstrated. A translator swap alone is insufficient: Qt language events do not by themselves recompute application-owned strings held by widgets, models, action metadata, caches or dynamic titles. Rebuilding the whole window risks destroying editing state and open dialogs; instead investigate explicit retranslation at ownership boundaries while preserving object identity and semantic item data. Newly created widgets should obtain text from the active translator. Audit menu and action refresh, shortcuts, options pages, docked and floating panels, dialogs, models, cached strings and dynamically refreshed labels individually.

For a future implementation, separate catalog preparation and validation from publication and retain the old translator until the replacement and preference persistence succeed. Treat source English as a valid no-translator candidate, not a load error. Specify and test rollback, translator precedence, repeated switches and notifications before choosing exact Qt event ordering; intermediate change events can otherwise expose mixed translations. Preserve the existing validation of imported catalogs and never change the process numeric locale.

Coordinate with #1488 before any direction-changing prototype. Its owner reports startup direction before frame construction, LTR canvas wrappers, and physical panel sides and workspace serialization that currently assume restart. A future live flip needs a common definition of physical versus logical panel sides, correct serialization, preservation of floating geometry, mixed-direction user content and canvas interaction. Do not duplicate its overlapping localization, frame, panel and canvas edits; rebase against the owner's final work.

## Risks / Trade-offs

- Partial translation creates a mixed interface → gate any exposed switch on a surface inventory and representative tests, with restart retained until coverage is complete.
- Translator replacement or persistence can fail midway → prototype transaction ordering and explicitly test rollback rather than assuming removal/install events are atomic.
- Rebuilding controls can reset selection, signals, layout or document state → update presentation in place and verify identifiers and state.
- RTL mirroring can move physical panel sides or alter canvas input → agree with #1488 and test direction round trips and serialized layouts.

## Migration Plan

First document findings and review the target with the #1488 owner. Build isolated representative experiments and tests in a later authorized implementation step. Only a separate, complete shipping change may replace the restart and imported-catalog requirements and update the trackers; revert to the existing startup path if the proposed transition cannot satisfy the contract.

## Source inventory and remaining evidence

| Surface | Observed construction or refresh path | Consequence for an experiment |
| --- | --- | --- |
| Translator and selection | `main.cpp` installs before the window; `localization.cpp` both loads and installs, falling back to System; `frame_preferences.cpp` saves a pending selection and preserves it on save failure. | Split preparation from installation and distinguish English from a failed explicit catalog. Verify failed save/load and repeated switches without discarding the active translator. |
| Commands, menus and shortcuts | `commands.cpp` stores a translated `displayLabel` when a command is added. `refresh()` reuses that cached value for ordinary actions, while some dynamic label providers translate on demand and others capture a translated label when registered (`frame_build.cpp`). Shortcut lists are separate; `menu_recent.cpp` reconstructs dynamic entries from file paths. | Recompute cached labels and captured provider values from canonical sources, refresh menu titles and detached actions, retain IDs and key sequences, and test dynamic menus and user file names. A plain `refresh()` is insufficient. |
| Options and controls | `options_bar_crop.cpp` inserts translated combo labels and associated data at page construction. | Retranslate items in place, preserving current semantic value, edits, signals and open popups; repeat for each options page, including inactive/lazy pages. |
| Docked/floating panels | `panel_host_build.cpp` constructs panels and gives `addPanel` translated names. | Refresh tab, floating title and panel contents without recreating panel identities or moving user layouts; audit all panel owners. |
| Dialogs and models | `frame_preferences.cpp` lazily creates and retains Preferences; `file_info_dialog.cpp` writes translated table headers and field-name cells; value cells contain metadata. `actions_tree_model.cpp` translates some data and headers when queried. | Existing dialogs need in-place updates; models need appropriate change notifications even where text is generated on demand. Preserve selections and user-authored text. |
| Locale and direction | `uiNumericLocale()` derives numeric formatting independently. #1488 reports startup-only RTL layout, physical panel sides and LTR canvas wrappers. | Keep locale unchanged; verify physical/logical side interpretation and round trips with #1488, including mixed-direction text and unchanged canvas coordinates. |

This is a representative source inventory, not an exhaustive audit. Event ordering, the complete list of cached strings, currently open modal dialogs, platform-owned text and RTL workspace migration remain unproven. No runtime experiments have been performed. Recommend retaining the restart contract until those gaps are closed by focused prototypes and Qt Test coverage; do not infer working live switching from Qt's `LanguageChange` notification alone.

## Extended inventory and experiment sequence

- **Menu hierarchy and shortcuts:** `CommandRegistry::buildMenuBar` in `commands.cpp` creates menu titles from translated path segments and actions from stored display labels. Dynamic label providers include both fresh translations and values captured when registered (`frame_build.cpp`). `menu_recent.cpp` reconstructs entries but keeps file names as user data. The keyboard-shortcuts dialog builds its own controls (`keyboard_shortcuts_dialog.cpp`). An experiment must inspect menu titles, standard and captured-provider actions, dynamic menus, the shortcuts dialog, and custom bindings after repeated changes; merely calling registry refresh cannot establish coverage.
- **Options bar:** `options_bar.cpp` and `options_bar_crop.cpp` construct translated labels, tooltips, actions and combo items; the crop ratio list includes data-bearing and user-preset entries. Compare an already visible page and a page first opened after the switch, preserve in-progress edits and combo item data, and exercise a preset without retranslating its user name.
- **Panel and workspace:** `panel_host_build.cpp` passes translated titles into groups; `panel_host_workspaces.cpp` pools the existing panel title when rearranging groups. Test docked and floating titles and contents, then switch workspace and round-trip saved layouts; preserving IDs alone does not refresh stored titles.
- **Dialogs and models:** Preferences and System Info can be retained after first construction (`frame_preferences.cpp`, `frame_system_info.cpp`); other dialogs are stack-created for an invocation (`frame_hdr.cpp`, `frame_place.cpp`). File Info stores translated headers and field names alongside unmodified metadata values; the Actions model returns translated text in `data()` and `headerData()`. Exercise open and reopened dialogs and signal model changes without resetting selections, editable content, or metadata values.
- **Existing tests:** `tst_ui_localization.cpp` covers localized construction, pending restart, failures, import and numeric locale, including `bundledCatalogsTranslateUi`, `toolOptionsKeepStableValues`, `explicitSelectionAppliesOnRestart`, `languageSaveFailurePreservesChoice`, `importsAndActivatesLocalCatalog`, and `numericLocaleIsIndependent`. These are startup-contract checks, not proof of in-process switching. Extend or complement them only in a shipping change with checks for before/after surfaces, multiple switches, load/save failure and preservation of dirty documents and layouts.

For a focused prototype, prepare a bundled and a partial imported candidate before changing the active translator; test English as a valid empty translator, failure to prepare, failure to persist, and transitions in both directions. Instrument event order and externally visible state before deciding how to suppress or recover from intermediate language events. Then test one cached command, one options page, a docked and floating panel, a retained dialog, a lazy dialog and a model; this sample is a feasibility probe, not evidence that all shell text has coverage. Include comma-decimal numeric input and a dirty document. RTL requires the separate direction experiment below. These experiments are **pending**; none were built or run in this investigation.

## Coordination with #1488

The #1488 owner reports that serialized workspace side/order is logical splitter order, whereas `PanelColumn::side`, `PanelHost::sideOf` and drag/resize target sides are physical; startup reconstruction performs the conversion. #1488 owns the startup RTL implementation. A future #1501 shipping change owns the live direction transition or rebuild and LTR↔RTL verification of multiple columns, floating panels, grips and drag/drop, including saved layout round trips and unchanged canvas coordinates and input. Rebase against #1488 before implementing the overlapping localization, frame, panel and canvas files. This is an ownership boundary, not runtime proof that a live flip works.
