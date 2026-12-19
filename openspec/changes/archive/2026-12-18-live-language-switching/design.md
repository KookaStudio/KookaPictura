# Design

## Context

`main.cpp` installs the startup translator before constructing the main window. The existing API combined loading and installation and emitted `LanguageChange` for each Qt install/remove step, which exposed mixed-language states and had no live publication result. Widgets and models cache translated text at construction, so a translator swap alone leaves existing UI stale.

## Decisions

### Prepare, then publish transactionally

`prepareUiTranslation` resolves the choice, loads and validates a bundled or imported catalog, and records the catalog language's text direction without touching the active translator. Source English is a successful candidate with no translator object. `applyPreparedUiTranslation` removes the old translator and installs the candidate while a temporary application event filter suppresses intermediate `LanguageChange` events; it restores the previous translator if installation fails. After a successful swap it sets the catalog direction and sends one final `LanguageChange`.

A permanent source-tracking translator records context/source pairs for GUI-thread lookups, including English source fallback and post-switch references. Background translations use Qt's normal lookup and never mutate the GUI text index. On the final event, an application relay walks existing widgets and actions and maps previously translated text to the new catalog using those records, including placeholder-bearing templates and plain-tooltip wrappers. Objects and state are preserved because properties are rewritten in place rather than rebuilding widgets. Explicit owners then fix canonical data the reverse map cannot infer: menus and command labels come from canonical command paths/specs, Preferences and File Info re-populate data-driven lists/items, panel groups re-derive canonical tab titles, the toolbox re-reads tool metadata, and the Actions model emits refresh notifications.

Preferences first prepares a strict candidate, saves preferences preserving unrelated keys, and only then publishes; preparation or save failures restore the selector and active language. If publication fails after save, preferences are written back to the previous selection and the selector is restored. Imported selection failure stays a failure rather than silently falling back because this is a live user action; startup retains the existing System fallback.

### Live retranslation boundaries

- Command registry `retranslate()` recomputes labels from canonical command specs for translatable entries only, updates menu titles from stored canonical paths, and re-evaluates state. The workspace switcher refreshes from the persisted workspace identity after the language change. Built-in names use the active catalog, and custom names stay verbatim. Views, controls, and actions that display user data bypass inference from their display strings.
- Preferences retranslates its window, paged list, language choices, minute and scale items in place, keeping the selected language item and other control values. Import help now says the catalog can be selected for immediate use.
- File Info re-derives localized category entries, table headers, and field-name cells from stored raw field sources while keeping metadata values and user edits.
- Panel groups re-derive hook-owned panel tab titles from canonical panel object names; their contents use the generic in-place pass plus dynamic refreshes.
- The Options bar is retranslated in place across all eagerly built pages; generic mapping preserves checks, current item data, values, and signals. Toolbox dynamic labels and tooltips refresh from the tool catalogue; status and Info tool hints refresh through `updateToolHint`/`updateStatus`.

### Direction transition

The active catalog determines LTR or RTL. A live direction change calls `QGuiApplication::setLayoutDirection`, which propagates to existing top-level windows. Canvas scrollbars and the Blur Gallery canvas keep explicit LTR layout so document coordinates, scrollbar movement, rulers, and pointer mapping do not mirror. Panel side calculations distinguish physical visual sides from logical splitter order under RTL, and workspace serialization saves logical sides so a round trip preserves panel identity and placement. Numeric locale remains the system locale. System UI language tries preferred languages in order and continues when a catalog is unavailable.

## Risks / Trade-offs

- The generic reverse-translation pass skips ambiguous old strings whose contexts now resolve differently; explicit canonical retranslation covers commands, panels, dialogs, models, and tool hints. A future surface caching a translated string outside these paths can be addressed by extending the explicit boundary.
- Existing English fallback uses source text; an imported catalog missing messages intentionally shows English mixed with translated rows.
- Platform-native dialogs and external/user-authored text remain platform/user owned.
