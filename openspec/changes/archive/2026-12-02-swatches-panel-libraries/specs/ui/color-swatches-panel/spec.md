# Swatches panel delta

## ADDED Requirements

### Requirement: Swatches panel display modes

The Swatches panel SHALL offer Text Only, Small Thumbnail, Large Thumbnail, Small List, and Large List. Small Thumbnail SHALL remain the default. Thumbnail modes SHALL reflow, list modes SHALL use one row per swatch with a color sample and name, and Text Only SHALL show the names without color samples. The active mode SHALL remain checked and survive an application restart. Switching modes SHALL preserve the swatch order and active swatch. Every mode SHALL keep the existing pick and delete modifiers.

#### Scenario: Swatch display modes preserve the active item [sw_mode_layout]
- **WHEN** a user marks a swatch and switches between every panel display mode
- **THEN** the thumbnail grid, named lists and names-only rows render in the chosen arrangement and the same swatch stays marked and actionable

#### Scenario: Swatch display mode persists [sw_mode_persists]
- **WHEN** a user selects Large List and loads a fresh Swatches panel from the same profile
- **THEN** Large List is active and checked and the swatch order stays the same

### Requirement: Rename a swatch from the panel

A plain double-click on a swatch, or choosing Rename Swatch from its context menu, SHALL open a name dialog for the clicked swatch. Acceptance with a nonblank name SHALL update the shared current swatch list and its tooltip. The update SHALL preserve the live store ID, position, color, and native color data. The accepted name and native color data SHALL survive reopening the durable store. Cancelling or accepting the same name SHALL leave the list unchanged.

#### Scenario: Rename updates the shared named swatch [sw_panel_rename]
- **WHEN** the user renames a swatch and reopens the current list
- **THEN** the new name is visible while the swatch ID, color, order, and any imported native color data are preserved

#### Scenario: Cancelling rename preserves the original [sw_panel_rename_cancel]
- **WHEN** the user closes the name dialog without accepting
- **THEN** the original name and color remain unchanged

### Requirement: Swatch library commands from the panel

The panel SHALL load both ACO and ASE using the shared preset codec. Load SHALL append, and Replace SHALL stage a readable library before asking whether to Save, Discard, or Cancel the current set. Save SHALL replace only after a successful complete save of the prior list. Discard SHALL publish only the loaded rows, and cancellation or save failure SHALL leave the current list unchanged. Save Swatches SHALL export the current set as ACO and Save Swatches For Exchange SHALL export it as ASE. Named supported files in the standard library folder SHALL offer Append and Replace through the panel, and Reset Swatches SHALL offer replace, append or cancel without a file-save prompt.

#### Scenario: ACO Load appends and ASE Replace can be cancelled [sw_library_append_replace]
- **WHEN** the user loads an ACO file and chooses an ASE file to replace it, first cancelling and then choosing Discard
- **THEN** Load preserves the earlier rows and appends the ACO swatches, Cancel preserves them, and Discard publishes only the ASE swatches

#### Scenario: Replace saves the prior set before publishing [sw_library_save_before_replace]
- **WHEN** the user chooses Save before replacing a library
- **THEN** the ACO file contains the entire previous set and the replacement becomes active only if the save completes

#### Scenario: A stale or failed replacement leaves current swatches intact [sw_library_stale_and_failed]
- **WHEN** another shared-store edit invalidates a pending replacement, or saving the prior set fails
- **THEN** the replacement cannot overwrite the current list

#### Scenario: The two save commands select their native formats [sw_library_save_formats]
- **WHEN** Save Swatches and Save Swatches For Exchange are each accepted with a filename
- **THEN** a readable ACO and ASE respectively contain the shared swatch names and colors

#### Scenario: Named libraries and reset are panel actions [sw_library_named_reset]
- **WHEN** a supported library exists in the standard folder and a user opens the panel menu
- **THEN** its named Append and Replace entries are offered, and Reset offers Replace, Append, and Cancel without losing the list on cancellation
