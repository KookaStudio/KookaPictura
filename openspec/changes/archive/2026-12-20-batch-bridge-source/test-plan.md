# Test plan — batch-bridge-source

Bridge resolution is exercised through the real main window and Files panel in
`tst_batch_run`; option validation and JSON round-trip are std tests in
`pictura-script`.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `bp_validate_action` | Validate options naming an absent action | Diagnostic names the action | `pictura-script::validate_rejects_a_missing_action` |
| `bp_validate_save_step` | Validate Override Save As for an action with no Save As | Save As diagnostic | `pictura-script::validate_override_save_needs_a_save_as_step` |
| `bp_validate_nested_save` | Validate Override Save As for an action that plays one with Save As | Passes | `pictura-script::validate_accepts_a_nested_save_as_step` |
| `bp_validate_folders` | Validate a missing source folder, then a missing destination folder | Each diagnostic names its folder | `pictura-script::validate_rejects_missing_folders` |
| `bp_validate_bridge` | Validate options with source `Bridge` and an empty source folder | Passes and round-trips as `bridge` | `pictura-script::validate_accepts_a_bridge_source_without_a_folder` |
| `bp_source_bridge_folder` | Navigate the Files panel to a folder with two PNGs and a subfolder PNG, clear selection, run a Bridge batch | Both top-level PNGs are rotated, the subfolder PNG is not | `tst_batch_run::bridgeSourceProcessesCurrentFolder` |
| `bp_source_bridge_selected` | Navigate the Files panel to a folder with two PNGs, select one, run a Bridge batch | Only the selected PNG is rotated; the other is unchanged | `tst_batch_run::bridgeSourceProcessesSelectedFiles` |
| `bd_controls` | Open the dialog and inspect its groups | Source combo lists Folder, Opened Files, Bridge; all other groups present | `tst_batch_dialog::dialogShowsEveryGroup` |
| `bd_enablement` | Choose Opened Files, then Bridge, and None destination | Source Choose, Include All Subfolders, destination Choose, override Save As, and File Naming controls are disabled | `tst_batch_dialog::controlsFollowSourceAndDestination` |
| `bd_naming_example` | `DOCUMENT NAME` + 1-digit serial + `extension`, start 3 | `MYFILE3.gif` | `tst_batch_dialog::exampleFollowsTheScheme` |
