# interop/plugin-sdk Specification

## Purpose

Defines the Rust-native C-ABI plug-in surface: discovery and `~` suppression,
ABI and capability negotiation, selector dispatch and menu models, the
Plug-in manager, Plug-ins preferences page, About Plug-in dialog and error
banner, and the host pixel/undo contract. Adobe binary plug-in compatibility
remains a non-goal.

## Requirements

### Requirement: Plug-in discovery honours suppression, additional folders and unsupported binaries

Discovery SHALL scan the application Plug-ins directory recursively and then
the Additional Plug-ins Folder, skipping any file or whole folder whose name
begins with `~`. An entry with an Adobe plug-in extension SHALL NOT be loaded,
SHALL NOT crash the host, and SHALL be reported as
`unsupported format (Adobe binary compatibility is a non-goal)`. A binary that
does not export the Kooka Pictura entry symbol SHALL be skipped without an
error. When two loaded plug-ins declare the same id, the first SHALL win and
the later one SHALL be reported and skipped.

#### Scenario: A tilde-prefixed entry is not loaded [plugin_discovery_tilde_suppressed]

- **WHEN** the Plug-ins folder contains a library named with a leading `~` and a `~`-prefixed folder holding another library
- **THEN** neither library is discovered and only the normal library is loaded

#### Scenario: Additional folder plug-ins load on the next launch [plugin_discovery_additional_folder]

- **WHEN** the Additional Plug-ins Folder preference points at a folder holding a plug-in and the manager is configured for a new launch
- **THEN** the plug-in from the additional folder is loaded

#### Scenario: Adobe binary is reported without loading [plugin_discovery_adobe_binary_reported]

- **WHEN** a stock Adobe plug-in binary is present in the Plug-ins folder
- **THEN** it is not loaded, no crash occurs, and the manager reports "unsupported format (Adobe binary compatibility is a non-goal)"

#### Scenario: Duplicate plug-in ids keep the first [plugin_discovery_duplicate_id]

- **WHEN** two libraries in the scan declare the same plug-in id
- **THEN** the first is registered and the second is skipped with a duplicate-id report

#### Scenario: Non-plug-in binary is skipped silently [plugin_discovery_non_pictura_skipped]

- **WHEN** the Plug-ins folder holds a shared library that does not export `kookapictura_plugin_entry_v1`
- **THEN** it is skipped without a manager error and the host remains usable

### Requirement: The loader validates the ABI and negotiates capabilities

The loader SHALL resolve only `kookapictura_plugin_entry_v1`, validate the
ABI major/minor/struct size header, read metadata strings, call `negotiate`
and `init`, grant only the intersection of wanted and host capabilities, and
keep the library mapped for the process lifetime. A major version mismatch
SHALL refuse the load with a diagnostic. A denied capability call SHALL return
`OP_ERR_CAPABILITY`. A plug-in name longer than 47 UTF-8 bytes SHALL be
truncated for menus and warned about in the manager. A plug-in returning
`OP_ERR_PANIC` from `process` SHALL be disabled and the host and document
SHALL remain usable.

#### Scenario: Major version mismatch is refused [plugin_loader_version_mismatch]

- **WHEN** a plug-in declares ABI major 2 while the host is at major 1
- **THEN** loading is refused with a version diagnostic and no plug-in is registered

#### Scenario: Capability negotiation denies an ungranted capability [plugin_capability_denied]

- **WHEN** a plug-in requests `OP_CAP_NETWORK`, which the host does not grant, and then calls a host function requiring an ungranted capability
- **THEN** negotiation grants only the allowed bits and the call returns `OP_ERR_CAPABILITY`

#### Scenario: A panicking plug-in is disabled and the host survives [plugin_panic_disables_and_host_survives]

- **WHEN** a loaded plug-in returns `OP_ERR_PANIC` from `process`
- **THEN** the manager reports `OP_ERR_PANIC`, disables the plug-in, and the host document remains usable

#### Scenario: A long plug-in name is truncated and warned [plugin_name_truncation_warning]

- **WHEN** a plug-in declares a name longer than 47 bytes
- **THEN** its menu label is a valid UTF-8 prefix of at most 47 bytes and the manager records a warning

### Requirement: Dispatch and menu models route by plug-in kind

Filter plug-ins SHALL appear under `Filter > <category>` (or `Filter > Other`
when the filter list overflows) and dispatch the Prepare, Start, Continue and
Finish selector sequence, rejecting an empty ROI with `OP_ERR_INVALID_ARG` and
accepting a 1×1 ROI. Format plug-ins SHALL contribute a type to the Open and
Save As filter lists and support a round-trip write/read within tolerance.
Import plug-ins SHALL appear under `File > Import`. `OP_SEL_ABOUT` SHALL be a
dedicated selector.

#### Scenario: Filter menu entry and selector sequence [plugin_filter_menu_and_dispatch]

- **WHEN** a filter plug-in is loaded and dispatched on a valid ROI
- **THEN** its entry appears under `Filter > <category>` and the plug-in receives Prepare, Start, Continue and Finish in order

#### Scenario: Filter overflow uses Other [plugin_filter_overflow_routes_to_other]

- **WHEN** the filter menu capacity is exceeded
- **THEN** the overflowing entries are placed under `Filter > Other`

#### Scenario: Format plug-in type and round trip [plugin_format_menu_round_trip]

- **WHEN** a format plug-in is loaded and a buffer is written then read through the format route
- **THEN** its type appears in the format filter list and the round-tripped data matches within the format tolerance

#### Scenario: Import plug-in menu route [plugin_import_menu_route]

- **WHEN** an import plug-in is loaded
- **THEN** its entry appears under `File > Import`

#### Scenario: Empty ROI is rejected and 1x1 is accepted [plugin_empty_and_one_pixel_roi]

- **WHEN** a filter dispatch is requested with a zero-width or zero-height ROI, then with a 1×1 ROI
- **THEN** the empty ROI returns `OP_ERR_INVALID_ARG` without calling the plug-in and the 1×1 ROI succeeds

### Requirement: Manager, preferences, About and error surfaces

The application SHALL provide a Plug-in manager dialog listing each plug-in's
id, kind, name, category, version, granted capabilities, source path and
enabled state, with enable/disable, reload and About actions. The
`Edit > Preferences > Plug-ins` page SHALL provide an Additional Plug-ins
Folder chooser, a reload button and a note about `~` suppression. `Help >
About Plug-in` and the manager's About action SHALL show the selected
plug-in's name, version, category and capabilities. ABI, capability,
unsupported-format and truncation failures SHALL appear in a non-modal error
banner. Disabled ids and the additional folder SHALL persist across launches.

#### Scenario: Manager lists plug-ins and toggles enablement [plugin_manager_lists_and_toggles]

- **WHEN** the manager dialog opens over a loaded plug-in and its enabled control is toggled
- **THEN** the table shows the plug-in columns and the enabled state and menu visibility follow

#### Scenario: About dialog shows plug-in details [plugin_about_dialog_shows_details]

- **WHEN** the user chooses Help > About Plug-in for a loaded plug-in
- **THEN** the dialog shows its name, version, category and capabilities

#### Scenario: Preferences page chooses the folder and reloads [plugin_preferences_page_folder_and_reload]

- **WHEN** the user sets the Additional Plug-ins Folder on the Plug-ins preferences page and presses Reload
- **THEN** the preference is saved and the plug-in service reloads from the new folder

#### Scenario: Error banner reports failures [plugin_error_banner_reports_failures]

- **WHEN** the Plug-ins folder contains an unsupported Adobe binary or a version-mismatched plug-in
- **THEN** the non-modal error banner is shown with the failure text

### Requirement: Host API enforces capabilities and undo atomicity

The host API SHALL copy pixels through host-owned buffers, reject empty ROIs,
enforce capability bits on every host call, and restore the document when an
`undo_begin` transaction is aborted. Disabled plug-ins SHALL be excluded from
menus and refuse dispatch.

#### Scenario: Host pixel access and undo abort [plugin_host_pixel_and_undo_contract]

- **WHEN** a plug-in reads and commits pixels, begins an undo transaction, mutates pixels and aborts
- **THEN** the read/commit works with host-owned buffers and abort restores the original pixels

#### Scenario: Disabled plug-in is hidden and blocked [plugin_disabled_plugin_is_hidden_and_blocked]

- **WHEN** a plug-in id is present in the disabled preference set
- **THEN** it is not shown in menus and dispatch to it is refused

#### Scenario: About data exposes granted capabilities [plugin_about_data_reports_capabilities]

- **WHEN** the manager's About data is requested for a loaded plug-in
- **THEN** it reports the name, version, category and granted capability names
