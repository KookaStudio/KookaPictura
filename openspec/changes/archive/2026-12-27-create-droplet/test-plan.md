# Test plan — create-droplet

Format, embedding, validation, input and launcher rules are std tests in
`pictura-script`. The command line is exercised by starting the real `pictura`
binary. The dialog runs in the real main window.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `dr_round_trip` | Write and read a droplet holding every step kind | Options and actions equal | `pictura-script::droplet_round_trips_every_step_kind` |
| `dr_embed_reachable` | Create for an action that plays a second, with a third in the set | Two actions embedded | `pictura-script::droplet_embeds_only_reachable_actions` |
| `dr_format_stable` | Read the checked-in version 1 file | Expected options and steps | `pictura-script::droplet_reads_the_version_1_fixture` |
| `dr_malformed` | Read non-JSON, a file without the marker, and version 2 | Each refused by name | `pictura-script::droplet_refuses_malformed_files` |
| `dr_edit_after_create` | Create, run with a different same-named action in the user's palette | Embedded steps ran | `tst_droplet_run::embeddedActionIgnoresTheUserLibrary` |
| `dr_none_needs_save` | Validate None without, then with, a Save step | Refused, then accepted | `pictura-script::droplet_none_needs_a_save_step` |
| `dr_batch_rules` | Validate a missing destination folder | Error names the folder | `pictura-script::droplet_applies_the_batch_rules` |
| `dr_inputs_folder` | Resolve a folder with recursion off, then on | Nested image only when on | `pictura-script::inputs_expand_folders` |
| `dr_inputs_dedupe` | Resolve a file and its folder | One input | `pictura-script::inputs_list_a_repeated_file_once` |
| `dr_inputs_error` | Run over a missing file, an empty folder, and a PNG, logging errors | PNG processed; log names both | `tst_droplet_run::unusableInputsAreLogged` |
| `dr_cli_run` | Run `--headless --droplet` over a PNG | Rotated copy, original unchanged, status 0 | `tst_droplet_run::headlessRunWritesTheDestination` |
| `dr_cli_failure` | Run over a corrupt PNG | stderr names it, status 1 | `tst_droplet_run::failedInputSetsTheStatus` |
| `dr_cli_refused` | Run a malformed droplet, then one without paths | Reason on stderr, status 2 | `tst_droplet_run::unusableDropletSetsTheStatus` |
| `dr_profile_untouched` | Seed a palette and session, run | Every profile file identical, none added but logs and locks | `tst_droplet_run::runLeavesTheProfileUntouched` |
| `dr_headless_dialog` | Run an action whose Save As PDF step has no path | Run ends, status 1, dialog named | `tst_droplet_run::dialogFailsAHeadlessInput` |
| `dr_dialog_stops` | Run a step that opens a dialog, then a Save | Status 1, input unchanged | `tst_droplet_run::dialogStopsBeforeALaterSave` |
| `dr_save_step` | Run a Save recorded on another file over two PNGs, destination None | Both replaced, recorded file unchanged | `tst_droplet_run::saveStepSavesTheInput` |
| `dr_save_as_step` | Run a Save As recorded with a path over two PNGs | One result each in the recorded folder, recorded file unchanged | `tst_droplet_run::saveAsStepKeepsTheInputName` |
| `dr_profile_unmigrated` | Run with legacy preferences in `state.json` only | Profile unchanged | `tst_droplet_run::unmigratedProfileIsLeftAlone` |
| `dr_history_log` | Run with the History Log enabled | Log holds Quit | `tst_droplet_run::historyLogRecordsTheRun` |
| `dr_output_matches` | Run the same droplet with and without `--headless` | Byte-identical outputs | `tst_droplet_run::progressAndHeadlessOutputsMatch` |
| `dr_launcher_quoting` | Generate for awkward paths and decode `Exec` | Original paths | `pictura-script::launcher_exec_round_trips_special_paths` |
| `dr_launcher_control` | Generate for a path with a newline | Refused | `pictura-script::launcher_refuses_control_characters` |
| `cd_menu` | Select an action, dispatch the command | Dialog opens on that action | `tst_droplet_dialog::commandOpensTheDialog` |
| `cd_menu_disabled` | Clear the library | Command disabled | `tst_droplet_dialog::commandDisabledWithoutActions` |
| `cd_controls` | Open the dialog | Droplet controls, no source chooser, suppress on | `tst_droplet_dialog::dialogShowsDropletControls` |
| `cd_default_location` | Change the action | File name follows | `tst_droplet_dialog::defaultLocationFollowsTheAction` |
| `cd_persist` | Create, reopen | Options and folder kept, Batch options unchanged | `tst_droplet_dialog::optionsPersistApartFromBatch` |
| `cd_create` | Accept with the launcher on | `.opd` loads; `.desktop` is executable and names it | `tst_droplet_dialog::acceptWritesDropletAndLauncher` |
| `cd_invalid` | Accept None without a save step | Reason shown, dialog open, no file | `tst_droplet_dialog::invalidOptionsKeepTheDialogOpen` |
| `cd_overwrite` | Accept over an existing file, decline | Dialog open, file unchanged | `tst_droplet_dialog::replacingAFileAsksFirst` |
| `cd_long_paths` | Set a long destination folder while the dialog is open | Dialog grows, naming rows do not overlap | `tst_droplet_dialog::longPathsGrowTheDialog` |
| `dc_progress_label` | Show a progress dialog with the chrome | Label below the title bar | `tst_dialog_chrome::progressDialogKeepsItsLabel` |
| `dc_restyled_box` | Restyle a shown message box | Text below the title bar | `tst_dialog_chrome::restyledMessageBoxKeepsItsText` |
| Launcher drop | Drop images on a created launcher in GNOME Files and KDE Dolphin | Progress window appears and files are processed | manual: needs a real desktop session and file manager |
