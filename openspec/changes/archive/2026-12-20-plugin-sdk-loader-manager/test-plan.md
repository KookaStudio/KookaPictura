# Test plan

Engine behaviour (ABI validation, discovery, metadata, capability negotiation,
host API, dispatch and menu models) is covered by `pictura-plugin` integration
tests. The Qt shell surfaces are covered by `tst_plugin_sdk`, which drives a
real main window offscreen and loads the built fixture libraries.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `plugin_discovery_tilde_suppressed` | Scan a temp folder with a `~` library, a `~` folder with a library, and a normal library. | Only the normal library is discovered. | `pictura-plugin::discovery_suppresses_tilde_files_and_folders` |
| `plugin_discovery_additional_folder` | Configure a manager with an empty base folder and an additional folder holding the filter fixture; configure a fresh manager with the same prefs. | The plug-in loads from the additional folder on the next launch. | `pictura-plugin::discovery_loads_additional_folder`, `tst_plugin_sdk::additionalFolderLoadsOnNextLaunch` |
| `plugin_discovery_adobe_binary_reported` | Put a file with an Adobe plug-in extension in the Plug-ins folder and configure the manager. | No crash; the manager reports `unsupported format (Adobe binary compatibility is a non-goal)`. | `pictura-plugin::discovery_reports_adobe_binary` |
| `plugin_discovery_duplicate_id` | Copy the filter fixture under two names and configure the manager. | First id wins; the duplicate is reported and skipped. | `pictura-plugin::duplicate_plugin_id_first_wins` |
| `plugin_discovery_non_pictura_skipped` | Put a non-library shared object in the Plug-ins folder and configure the manager. | Skipped without an error; host usable. | `pictura-plugin::non_pictura_binary_is_skipped` |
| `plugin_loader_version_mismatch` | Load the ABI major 2 fixture. | Load refused with a version diagnostic and no registered plug-in. | `pictura-plugin::loader_refuses_major_version_mismatch` |
| `plugin_capability_denied` | Load the network-requesting fixture and dispatch it. | Granted caps exclude network; the denied host call returns `OP_ERR_CAPABILITY`. | `pictura-plugin::capability_negotiation_denies_network` |
| `plugin_panic_disables_and_host_survives` | Dispatch the panic fixture, then inspect the manager and host state. | Reports `OP_ERR_PANIC`, disables the plug-in, host document remains usable. | `pictura-plugin::panic_in_process_disables_plugin` |
| `plugin_name_truncation_warning` | Load the long-name fixture. | Menu label is at most 47 UTF-8 bytes on a character boundary; warning recorded. | `pictura-plugin::long_name_is_truncated_with_warning` |
| `plugin_filter_menu_and_dispatch` | Load the filter fixture and dispatch on a valid ROI. | Entry under `Filter > Fixture > Fixture Filter`; selectors Prepare, Start, Continue, Finish in order. | `pictura-plugin::filter_menu_and_dispatch_sequence`, `tst_plugin_sdk::filterImportMenusPopulate` |
| `plugin_filter_overflow_routes_to_other` | Build filter menus with a capacity of one for two filter plug-ins. | Overflow entry path is `Filter > Other`. | `pictura-plugin::filter_overflow_routes_to_other` |
| `plugin_format_menu_round_trip` | Load the format fixture and round-trip through an in-process format plug-in. | Format label appears in Open/Save filters; round-trip bytes match. | `pictura-plugin::format_plugin_menu_and_round_trip`, `tst_plugin_sdk::formatFiltersInOpenSave` |
| `plugin_import_menu_route` | Load the import fixture. | Entry under `File > Import`. | `pictura-plugin::import_plugin_menu_route`, `tst_plugin_sdk::filterImportMenusPopulate` |
| `plugin_empty_and_one_pixel_roi` | Dispatch filter with zero-sized ROI, then 1×1. | Zero ROI returns `OP_ERR_INVALID_ARG` without calling plug-in; 1×1 succeeds. | `pictura-plugin::empty_and_one_pixel_roi` |
| `plugin_manager_lists_and_toggles` | Open the manager dialog over a loaded plug-in and toggle enabled. | Columns and row shown; enable state and menu visibility follow. | `tst_plugin_sdk::managerListsAndToggles` |
| `plugin_about_dialog_shows_details` | Trigger Help > About Plug-in and inspect the dialog. | Name, version, category and capabilities shown. | `tst_plugin_sdk::aboutDialogShowsDetails` |
| `plugin_preferences_page_folder_and_reload` | Open Plug-ins preferences, set folder, press Reload. | Preference saved; service reloads and picks up the folder's plug-in. | `tst_plugin_sdk::preferencesPageFolderAndReload` |
| `plugin_error_banner_reports_failures` | Configure with an unsupported Adobe binary and version-mismatched fixture. | Non-modal error banner visible with failure text. | `tst_plugin_sdk::errorBannerReportsFailures` |
| `plugin_host_pixel_and_undo_contract` | Read/commit pixels through the host API, begin undo, mutate and abort. | Pixel read/commit works; abort restores original pixels. | `pictura-plugin::host_api_pixel_and_undo_contract` |
| `plugin_disabled_plugin_is_hidden_and_blocked` | Configure with the filter id disabled. | Menu excludes it; dispatch refused. | `pictura-plugin::disabled_plugin_is_hidden_and_blocked`, `tst_plugin_sdk::disabledStatePersists` |
| `plugin_about_data_reports_capabilities` | Request manager About data for the filter fixture. | Reports name, version, category and granted capability names. | `pictura-plugin::about_data_reports_capabilities` |
